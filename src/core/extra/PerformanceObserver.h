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

#ifndef __StarfishPerformanceObserver__
#define __StarfishPerformanceObserver__

#include "binding/ScriptWrappable.h"
#include "core/extra/PerformanceEntry.h"

namespace Starfish {

class Performance;

class PerformanceObserverCallback : public gc {
public:
    static PerformanceObserverCallback* toPerformanceObserverCallback(
        ScriptValue value)
    {
        return new PerformanceObserverCallback(value);
    }

    ScriptValue value() const
    {
        return m_value;
    }

private:
    explicit PerformanceObserverCallback(ScriptValue value)
        : m_value(value)
    {
    }
    ScriptValue m_value;
};

struct PerformanceObserverCallbackOptions {
    DEFINE_GETTER_SETTER(uint64_t, droppedEntriesCount, DroppedEntriesCount)
private:
    uint64_t m_droppedEntriesCount{ 0 };
};

struct PerformanceObserverInit {
    bool hasEntryTypes() const
    {
        return m_hasEntryTypes;
    }
    const GCVector<String*>& entryTypes() const
    {
        return m_entryTypes;
    }
    void setEntryTypes(const GCVector<String*>& types)
    {
        m_entryTypes = types;
        m_hasEntryTypes = true;
    }
    String* type() const
    {
        return m_type.valueOr(String::emptyString);
    }
    bool hasType() const
    {
        return m_type.hasValue();
    }
    void setType(String* type)
    {
        m_type = type;
    }
    DEFINE_GETTER_SETTER_WITH_HASFLAG(bool, buffered, Buffered)

private:
    GCVector<String*> m_entryTypes;
    Optional<String*> m_type;
    bool m_hasEntryTypes{ false };
    bool m_buffered{ false };
    bool m_hasBuffered{ false };
};

class PerformanceObserver final : public ScriptWrappable {
public:
    PerformanceObserver(ExecutionContext* context,
                        PerformanceObserverCallback* callback);
    DECLARE_SCRIPT_BINDING_REQUIRED_FUNCTIONS(PerformanceObserver)
    void observe(const PerformanceObserverInit& options = {});
    void disconnect();
    GCVector<PerformanceEntry*> takeRecords();

    static ScriptObject createSupportedEntryTypes(
        Escargot::ExecutionStateRef* state);
    bool enqueue(PerformanceEntry* entry);
    void notify();

private:
    enum class Mode : uint8_t { Undefined, Single, Multiple };
    Performance* m_performance;
    ScriptValue m_callback;
    GCVector<PerformanceEntry*> m_buffer;
    Mode m_mode{ Mode::Undefined };
    uint8_t m_types{ 0 };
    bool m_reportDroppedEntries{ false };
};

} // namespace Starfish

#endif
