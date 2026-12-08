/*
 * Copyright (c) 2020-present Samsung Electronics Co., Ltd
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
#include "core/extra/PerformanceClock.h"
#include "Starfish.h"
#include "binding/ScriptWrappable.h"
#include "core/modules/profiling/Profiling.h"
#include "core/dom/ExecutionContext.h"
#include "core/extra/Performance.h"
#include "core/extra/PerformanceTimingNames.h"
#include "core/extra/PerformanceMark.h"
#include "core/extra/PerformanceMeasure.h"
#include "binding/generated/DOMStringOrPerformanceMeasureOptionsUnion.h"
#include "core/dom/DOMException.h"
#include "core/extra/PerformanceObserver.h"
#include "core/modules/message_loop/MessageLoop.h"
#include "core/page/WebBase.h"
#include "core/dom/Event.h"
#ifdef STARFISH_WEBWORKER_NOT_HOST
#include "core/dom/Document.h"
#include "core/extra/PerformanceNavigationTiming.h"
#include "core/page/Window.h"
#endif
#ifdef STARFISH_ENABLE_WORKER
#include "core/modules/worker/WorkerGlobalScope.h"
#endif

namespace Starfish {

Performance::Performance(ExecutionContext* executionContext)
    : m_executionContext(executionContext)
    , m_lastEntryId(std::uniform_int_distribution<uint32_t>(100, 10000)(
          executionContext->webBase()->randomEngine()))
{
#ifdef STARFISH_WEBWORKER_NOT_HOST
    if (executionContext->hasDocument()) {
        auto* legacy = new PerformanceTiming(executionContext);
        m_legacyTiming = legacy;
        auto* entry = new PerformanceNavigationTiming(executionContext, legacy);
        auto id = nextEntryId();
        entry->assignIdentifiers(id, id);
        m_navigation = entry;
        // Navigation Timing exposes the live entry during parsing and notifies
        // observers only after loadEventEnd is recorded.
        m_entries.push_back(entry);
    }
#endif
}

double Performance::now()
{
    return (coarsePerformanceMicroseconds(performanceClockMicroseconds()) -
            m_executionContext->createdTick()) /
           1000.0;
}

double Performance::timeOrigin()
{
    return m_executionContext->createdTick() / 1000.0;
}

// Performance Timeline API implementation
// https://w3c.github.io/performance-timeline/

GCVector<PerformanceEntry*> Performance::getEntries()
{
    auto result = m_entries;
    std::stable_sort(result.begin(), result.end(),
                     [](PerformanceEntry* a, PerformanceEntry* b) {
                         return a->startTime() < b->startTime();
                     });
    return result;
}

GCVector<PerformanceEntry*> Performance::getEntriesByType(String* entryType)
{
    GCVector<PerformanceEntry*> result;
    for (size_t i = 0; i < m_entries.size(); i++) {
        if (m_entries[i]->entryType()->equals(entryType)) {
            result.push_back(m_entries[i]);
        }
    }
    std::stable_sort(result.begin(), result.end(),
                     [](PerformanceEntry* a, PerformanceEntry* b) {
                         return a->startTime() < b->startTime();
                     });
    return result;
}

GCVector<PerformanceEntry*> Performance::getEntriesByName(
    String* name, Optional<String*> entryType)
{
    GCVector<PerformanceEntry*> result;
    for (size_t i = 0; i < m_entries.size(); i++) {
        if (m_entries[i]->name()->equals(name)) {
            if (!entryType.hasValue() ||
                m_entries[i]->entryType()->equals(entryType.value())) {
                result.push_back(m_entries[i]);
            }
        }
    }
    std::stable_sort(result.begin(), result.end(),
                     [](PerformanceEntry* a, PerformanceEntry* b) {
                         return a->startTime() < b->startTime();
                     });
    return result;
}

// User Timing API implementation
// https://w3c.github.io/user-timing/

PerformanceMark* Performance::mark(String* name)
{
    return mark(name, {});
}

PerformanceMeasure* Performance::measure(String* name)
{
    return measure(name, {});
}

PerformanceMark* Performance::mark(String* name,
                                   const PerformanceMarkOptions& options)
{
    auto* entry = new PerformanceMark(m_executionContext, name, options);
    addEntry(entry);
    return entry;
}

// User Timing reserves all legacy PerformanceTiming members on Window,
// including attributes whose event has not occurred. Worker has no such
// reserved names.
Optional<double> Performance::legacyTimingValue(String* name) const
{
#ifdef STARFISH_WEBWORKER_NOT_HOST
    if (m_legacyTiming)
        return m_legacyTiming->namedTimestamp(name);
#endif
    return {};
}

double Performance::markTimestamp(String* name)
{
#ifdef STARFISH_WEBWORKER_NOT_HOST
    if (auto legacy = legacyTimingValue(name)) {
        if (!legacy.value())
            throw new DOMException(m_executionContext,
                                   DOMException::INVALID_ACCESS_ERR);
        return legacy.value() - m_legacyTiming.value()->navigationStart();
    }
#endif
    if (!m_executionContext->hasDocument()) {
        // Converting a legacy navigation attribute requires a Window, even
        // when a Worker has previously created a mark with that name.
#define TIMING_NAME(attribute) #attribute,
        static constexpr const char* names[] = {
            STARFISH_LEGACY_TIMING_ATTRIBUTES(TIMING_NAME)
        };
#undef TIMING_NAME
        for (auto* attribute : names) {
            if (name->equals(attribute, strlen(attribute)))
                throw new DOMException(
                    m_executionContext, DOMException::SCRIPT_TYPE_ERR,
                    "Navigation timestamps require a Window");
        }
    }
    for (auto it = m_entries.rbegin(); it != m_entries.rend(); ++it) {
        if ((*it)->entryType()->equals("mark") && (*it)->name()->equals(name))
            return (*it)->startTime();
    }
    throw new DOMException(m_executionContext, DOMException::SYNTAX_ERR);
}

double Performance::markTimestamp(const DOMStringOrdouble& value)
{
    if (value.isDOMStringValue())
        return markTimestamp(value.getDOMStringValue());
    double time = value.getdoubleValue();
    if (!std::isfinite(time) || time < 0)
        throw new DOMException(m_executionContext,
                               DOMException::SCRIPT_TYPE_ERR,
                               "Timestamp must be non-negative");
    return time;
}

PerformanceMeasure* Performance::measure(
    String* name, const DOMStringOrPerformanceMeasureOptions& startOrOptions,
    Optional<String*> endMark)
{
    PerformanceMeasureOptions options;
    if (startOrOptions.isPerformanceMeasureOptionsValue())
        options = startOrOptions.getPerformanceMeasureOptionsValue();
    bool hasStart = !options.start().isNoneValue();
    bool hasEnd = !options.end().isNoneValue();
    bool hasDuration = options.hasDuration();
    if ((hasStart || hasEnd || hasDuration || options.hasDetail()) &&
        (endMark || (!hasStart && !hasEnd) ||
         (hasStart && hasEnd && hasDuration)))
        throw new DOMException(m_executionContext,
                               DOMException::SCRIPT_TYPE_ERR,
                               "Invalid measure options");

    if (hasDuration &&
        (!std::isfinite(options.duration()) || options.duration() < 0))
        throw new DOMException(m_executionContext,
                               DOMException::SCRIPT_TYPE_ERR,
                               "Duration must be a finite non-negative number");

    double end;
    if (endMark)
        end = markTimestamp(endMark.value());
    else if (hasEnd)
        end = markTimestamp(options.end());
    else if (hasStart && hasDuration)
        end = markTimestamp(options.start()) + options.duration();
    else
        end = now();
    double start = 0;
    if (hasStart)
        start = markTimestamp(options.start());
    else if (hasEnd && hasDuration)
        start = end - options.duration();
    else if (startOrOptions.isDOMStringValue())
        start = markTimestamp(startOrOptions.getDOMStringValue());

    auto* entry = new PerformanceMeasure(m_executionContext, name, start, end,
                                         options.detail());
    addEntry(entry);
    return entry;
}

void Performance::clearMarks(Optional<String*> markName)
{
    if (!markName.hasValue()) {
        // Clear all marks
        GCVector<PerformanceEntry*> newEntries;
        for (size_t i = 0; i < m_entries.size(); i++) {
            if (!m_entries[i]->entryType()->equals("mark")) {
                newEntries.push_back(m_entries[i]);
            }
        }
        m_entries = newEntries;
    } else {
        // Clear specific mark
        GCVector<PerformanceEntry*> newEntries;
        for (size_t i = 0; i < m_entries.size(); i++) {
            if (!(m_entries[i]->entryType()->equals("mark") &&
                  m_entries[i]->name()->equals(markName.value()))) {
                newEntries.push_back(m_entries[i]);
            }
        }
        m_entries = newEntries;
    }
}

void Performance::clearMeasures(Optional<String*> measureName)
{
    if (!measureName.hasValue()) {
        // Clear all measures
        GCVector<PerformanceEntry*> newEntries;
        for (size_t i = 0; i < m_entries.size(); i++) {
            if (!m_entries[i]->entryType()->equals("measure")) {
                newEntries.push_back(m_entries[i]);
            }
        }
        m_entries = newEntries;
    } else {
        // Clear specific measure
        GCVector<PerformanceEntry*> newEntries;
        for (size_t i = 0; i < m_entries.size(); i++) {
            if (!(m_entries[i]->entryType()->equals("measure") &&
                  m_entries[i]->name()->equals(measureName.value()))) {
                newEntries.push_back(m_entries[i]);
            }
        }
        m_entries = newEntries;
    }
}

void Performance::clearResourceTimings()
{
    m_resourceCount = 0;
    // Clear all resource timing entries
    GCVector<PerformanceEntry*> newEntries;
    for (size_t i = 0; i < m_entries.size(); i++) {
        if (!m_entries[i]->entryType()->equals("resource")) {
            newEntries.push_back(m_entries[i]);
        }
    }
    m_entries = newEntries;
}

Performance* Performance::forContext(ExecutionContext* context)
{
#ifdef STARFISH_WEBWORKER_NOT_HOST
    if (context->hasDocument()) {
        return context->document()->window()->performance();
    }
#endif
#ifdef STARFISH_ENABLE_WORKER
    return context->workerGlobalScope()->performance();
#else
    STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
#endif
}

Performance::ObserverRegistry& Performance::observerRegistry()
{
    if (!m_observerRegistry) {
        m_observerRegistry = new ObserverRegistry();
    }
    return *m_observerRegistry.value();
}

ScriptObject Performance::supportedEntryTypes(
    Escargot::ExecutionStateRef* state)
{
    auto& types = observerRegistry().supportedEntryTypes;
    if (!types) {
        types = PerformanceObserver::createSupportedEntryTypes(state);
    }
    return types.value();
}

void Performance::registerObserver(PerformanceObserver* observer)
{
    auto& observers = observerRegistry().observers;
    if (std::find(observers.begin(), observers.end(), observer) ==
        observers.end()) {
        observers.push_back(observer);
    }
}

void Performance::unregisterObserver(PerformanceObserver* observer)
{
    if (m_observerRegistry) {
        auto& observers = m_observerRegistry->observers;
        auto it = std::find(observers.begin(), observers.end(), observer);
        if (it != observers.end()) {
            observers.erase(it);
        }
    }
}

void Performance::queueObserverTask()
{
    if (m_observerRegistry->taskQueued) {
        return;
    }
    m_observerRegistry->taskQueued = true;
    m_executionContext->webBase()->messageLoop()->addIdler(
        m_executionContext->globalScope(),
        [](size_t, void* data) {
            auto* registry = static_cast<ObserverRegistry*>(data);
            registry->taskQueued = false;
            // Callbacks may register or disconnect observers during delivery.
            auto observers = registry->observers;
            for (auto* observer : observers) {
                observer->notify();
            }
        },
        m_observerRegistry.value());
}

void Performance::identifyEntry(PerformanceEntry* entry)
{
    entry->assignIdentifiers(nextEntryId(),
#ifdef STARFISH_WEBWORKER_NOT_HOST
                             m_navigation ? m_navigation->id() : 0
#else
                             0
#endif
    );
}

void Performance::addEntry(PerformanceEntry* entry)
{
    if (!entry->id())
        identifyEntry(entry);
    if (entry->entryType()->equals("resource")) {
        enqueueResource(entry);
    } else {
        m_entries.push_back(entry);
    }
    notifyObservers(entry);
}

uint64_t Performance::nextEntryId()
{
    // Performance Timeline permits a fixed small increment per global.
    return m_lastEntryId += 7;
}

void Performance::recordResource(String* name, String* initiator, double start,
                                 double end, const ResourceTimingInfo& timing)
{
#ifdef STARFISH_WEBWORKER_NOT_HOST
    if (initiator->equals("navigation") && m_navigation) {
        m_navigation->setName(name);
        m_navigation->updateResponse(start, end, timing);
        return;
    }
#endif
    auto* entry = new PerformanceResourceTiming(
        m_executionContext, name,
        String::createASCIIStringWithNoCopy("resource"), initiator, start, end,
        timing);
    addEntry(entry);
}

#ifdef STARFISH_WEBWORKER_NOT_HOST
void Performance::finishNavigation()
{
    if (m_navigation)
        notifyObservers(m_navigation.value());
}

void Performance::setNavigationType(String* type)
{
    if (m_navigation)
        m_navigation->setType(type);
}
#endif

EventListener* Performance::onresourcetimingbufferfull()
{
    return getAttributeEventListener(
        String::createASCIIStringWithNoCopy("resourcetimingbufferfull"));
}

void Performance::setOnresourcetimingbufferfull(EventListener* listener)
{
    auto* type =
        String::createASCIIStringWithNoCopy("resourcetimingbufferfull");
    if (listener)
        setAttributeEventListener(type, listener);
    else
        clearAttributeEventListener(type);
}

void Performance::enqueueResource(PerformanceEntry* entry)
{
    if (!m_secondaryBuffer && m_resourceCount < m_resourceCapacity) {
        ++m_resourceCount;
        m_entries.push_back(entry);
        return;
    }
    ++m_droppedResources;
    if (!m_secondaryBuffer) {
        m_secondaryBuffer = new SecondaryBuffer();
        m_executionContext->webBase()->messageLoop()->addIdler(
            m_executionContext->globalScope(),
            [](size_t, void* data) {
                static_cast<Performance*>(data)->drainSecondaryResourceBuffer();
            },
            this);
    }
    m_secondaryBuffer->entries.push_back(entry);
}

void Performance::drainSecondaryResourceBuffer()
{
    auto& pending = m_secondaryBuffer->entries;
    while (!pending.empty()) {
        size_t before = pending.size();
        if (m_resourceCount >= m_resourceCapacity) {
            dispatchEventByUA(new Event(
                m_executionContext,
                String::createASCIIStringWithNoCopy("resourcetimingbufferfull"),
                EventInit(false, false)));
        }
        size_t count = std::min<size_t>(
            pending.size(), m_resourceCapacity > m_resourceCount
                                ? m_resourceCapacity - m_resourceCount
                                : 0);
        m_entries.insert(m_entries.end(), pending.begin(),
                         pending.begin() + count);
        m_resourceCount += count;
        pending.erase(pending.begin(), pending.begin() + count);
        if (pending.size() >= before)
            break;
    }
    m_secondaryBuffer.reset();
}

void Performance::notifyObservers(PerformanceEntry* entry)
{
    if (m_observerRegistry) {
        for (auto* observer : m_observerRegistry->observers) {
            if (observer->enqueue(entry)) {
                queueObserverTask();
            }
        }
    }
}

ScriptObject Performance::toJSON()
{
    ScriptBindingInstance* instance =
        m_executionContext->scriptBindingInstance();
    ScriptObject result = createEmptyScriptObject(instance);

    setScriptObjectProperty(
        instance, result,
        createScriptValue(String::createASCIIStringWithNoCopy("timeOrigin")),
        createScriptValue(timeOrigin()));

    return result;
}

} // namespace Starfish
