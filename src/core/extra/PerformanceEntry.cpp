/*
 * Copyright (c) 2024-present Samsung Electronics Co., Ltd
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
#include "PerformanceEntry.h"
#include "core/page/WindowOrWorkerGlobalScope.h"
#include "core/dom/StructuredSerializeOptions.h"

namespace Starfish {

PerformanceEntry::PerformanceEntry(ExecutionContext* executionContext)
    : ScriptWrappable(this)
    , m_executionContext(executionContext)
    , m_name(String::emptyString)
    , m_entryType(String::emptyString)
    , m_startTime(0.0)
    , m_duration(0.0)
{
}

ScriptBindingInstance* PerformanceEntry::scriptBindingInstance()
{
    return m_executionContext->scriptBindingInstance();
}

ScriptObject PerformanceEntry::toJSON()
{
    ScriptBindingInstance* instance = scriptBindingInstance();
    ScriptObject result = createEmptyScriptObject(instance);

    setScriptObjectProperty(
        instance, result,
        createScriptValue(String::createASCIIStringWithNoCopy("name")),
        createScriptValue(m_name));
    setScriptObjectProperty(
        instance, result,
        createScriptValue(String::createASCIIStringWithNoCopy("entryType")),
        createScriptValue(m_entryType));
    setScriptObjectProperty(
        instance, result,
        createScriptValue(String::createASCIIStringWithNoCopy("startTime")),
        createScriptValue(m_startTime));
    setScriptObjectProperty(
        instance, result,
        createScriptValue(String::createASCIIStringWithNoCopy("duration")),
        createScriptValue(duration()));

    setScriptObjectProperty(
        instance, result,
        createScriptValue(String::createASCIIStringWithNoCopy("id")),
        createScriptValue(static_cast<double>(id())));
    setScriptObjectProperty(
        instance, result,
        createScriptValue(String::createASCIIStringWithNoCopy("navigationId")),
        createScriptValue(static_cast<double>(navigationId())));
    return result;
}

void PerformanceUserTimingEntry::setClonedDetail(ExecutionContext* context,
                                                 ScriptValue detail)
{
    if (detail != scriptNull() && detail != scriptUndefined()) {
        m_detail = WindowOrWorkerGlobalScope::structuredClone(context, context,
                                                              detail, {});
    }
}

ScriptObject PerformanceUserTimingEntry::toJSON()
{
    auto* result = PerformanceEntry::toJSON();
    setScriptObjectProperty(
        scriptBindingInstance(), result,
        createScriptValue(String::createASCIIStringWithNoCopy("detail")),
        m_detail);
    return result;
}
} // namespace Starfish
