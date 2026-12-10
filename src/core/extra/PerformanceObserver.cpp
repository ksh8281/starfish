/*
 * Copyright (c) 2026-present Samsung Electronics Co., Ltd
 *
 *  This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU Lesser General Public
 *  License as published by the Free Software Foundation; either
 *  version 2.1 of the License, or (at your option) any later version.
 *
 *  This library is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *  Lesser General Public License for more details.
 *
 *  You should have received a copy of the GNU Lesser General Public
 *  License along with this library; if not, write to the Free Software
 *  Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301
 *  USA
 */

#include "StarfishConfig.h"
#include <EscargotPublic.h>
#include "binding/ScriptBindingInstance.h"
#include "core/dom/DOMException.h"
#include "core/extra/Performance.h"
#include "core/extra/PerformanceObserver.h"
#include "core/extra/PerformanceObserverEntryList.h"

namespace Starfish {

// Performance Timeline exposes only entry types produced by this engine.
// Keep the frozen list in alphabetical order in every realm.
enum EntryTypeIndex : uint8_t { Mark, Measure, Navigation, ResourceEntry };
static constexpr struct {
    const char* name;
    size_t length;
} entryTypes[] = { { "mark", sizeof("mark") - 1 },
                   { "measure", sizeof("measure") - 1 },
                   { "navigation", sizeof("navigation") - 1 },
                   { "resource", sizeof("resource") - 1 } };

static uint8_t entryTypeBit(String* type)
{
    for (size_t i = 0; i < sizeof(entryTypes) / sizeof(entryTypes[0]); ++i) {
        if (type->equals(entryTypes[i].name, entryTypes[i].length)) {
            return 1U << i;
        }
    }
    return 0;
}

Escargot::ValueRef* supportedEntryTypesPerformanceObserverGetterFunction(
    Escargot::ExecutionStateRef* state, Escargot::ValueRef*, size_t,
    Escargot::ValueRef**, bool)
{
    // The frozen array belongs to the getter's realm, including borrowed calls.
    auto* context = fetchExecutionContext(state->context());
    return Performance::forContext(context)->supportedEntryTypes(state);
}

ScriptObject PerformanceObserver::createSupportedEntryTypes(
    Escargot::ExecutionStateRef* state)
{
    using namespace Escargot;
    auto* array = ArrayObjectRef::create(state);
    size_t index = 0;
    for (size_t i = 0; i < sizeof(entryTypes) / sizeof(entryTypes[0]); ++i) {
        if (i == Navigation &&
            !fetchExecutionContext(state->context())->hasDocument())
            continue;
        array->defineDataProperty(state, ValueRef::create(index++),
                                  StringRef::createFromASCII(
                                      entryTypes[i].name, entryTypes[i].length),
                                  true, true, true);
    }
    array->setIntegrityLevel(state, false);
    return array;
}

PerformanceObserver::PerformanceObserver(ExecutionContext* context,
                                         PerformanceObserverCallback* callback)
    : ScriptWrappable(this)
    , m_performance(Performance::forContext(context))
    , m_callback(callback->value())
{
    if (!isCallableScriptValue(m_callback)) {
        throw new DOMException(context, DOMException::SCRIPT_TYPE_ERR,
                               "The observer callback must be callable.");
    }
}

ScriptBindingInstance* PerformanceObserver::scriptBindingInstance()
{
    return m_performance->scriptBindingInstance();
}

void PerformanceObserver::observe(const PerformanceObserverInit& options)
{
    auto* context = m_performance->executionContext();
    // The Performance Timeline observe algorithm rejects extra members with
    // entryTypes. The tentative buffered-flag WPT instead accepts buffered in
    // list mode and only replays entries for single-type observers.
    if (options.hasEntryTypes() == options.hasType()) {
        throw new DOMException(context, DOMException::SCRIPT_TYPE_ERR,
                               "Specify either entryTypes or type.");
    }
    Mode mode = options.hasEntryTypes() ? Mode::Multiple : Mode::Single;
    if (m_mode != Mode::Undefined && m_mode != mode) {
        throw new DOMException(
            context, DOMException::INVALID_MODIFICATION_ERR,
            "An observer cannot switch between type and entryTypes.");
    }
    m_mode = mode;
    m_reportDroppedEntries = true;
    uint8_t types = 0;
    if (mode == Mode::Multiple) {
        for (auto* type : options.entryTypes()) {
            types |= entryTypeBit(type);
        }
    } else {
        types = entryTypeBit(options.type());
    }
    if (!context->hasDocument())
        types &= ~(1U << Navigation);
    if (!types) {
        return;
    }
    m_types = mode == Mode::Multiple ? types : (m_types | types);
    m_performance->registerObserver(this);
    if (mode == Mode::Single && options.buffered()) {
        for (auto* entry : m_performance->getEntriesByType(options.type())) {
            m_buffer.push_back(entry);
        }
        m_performance->queueObserverTask();
    }
}

void PerformanceObserver::disconnect()
{
    m_performance->unregisterObserver(this);
    m_types = 0;
    m_buffer.clear();
}

bool PerformanceObserver::enqueue(PerformanceEntry* entry)
{
    if (!(m_types & entryTypeBit(entry->entryType()))) {
        return false;
    }
    m_buffer.push_back(entry);
    return true;
}

GCVector<PerformanceEntry*> PerformanceObserver::takeRecords()
{
    GCVector<PerformanceEntry*> entries;
    entries.swap(m_buffer);
    return entries;
}

void PerformanceObserver::notify()
{
    if (m_buffer.empty()) {
        return;
    }
    auto* instance = scriptBindingInstance();
    auto* list = new PerformanceObserverEntryList(instance, takeRecords());
    using namespace Escargot;
    auto options =
        Evaluator::execute(
            instance->scriptContext(),
            [](ExecutionStateRef* state, bool includeDroppedCount,
               uint64_t count) -> ValueRef* {
                auto* object = ObjectRef::create(state);
                if (includeDroppedCount) {
                    object->defineDataProperty(
                        state,
                        StringRef::createFromASCII("droppedEntriesCount"),
                        ValueRef::create(count), true, true, true);
                }
                return object;
            },
            m_reportDroppedEntries,
            (m_types & (1U << ResourceEntry))
                ? m_performance->droppedResourceEntries()
                : uint64_t(0))
            .result;
    m_reportDroppedEntries = false;
    ScriptValue args[] = { list->scriptValue(), scriptValue(), options };
    callScriptFunction(instance, m_callback, args, 3, scriptValue());
}

} // namespace Starfish
