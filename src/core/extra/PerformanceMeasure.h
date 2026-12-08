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

#ifndef __StarfishPerformanceMeasure__
#define __StarfishPerformanceMeasure__
#include "core/extra/PerformanceEntry.h"
#include "binding/generated/DOMStringOrdoubleUnion.h"

namespace Starfish {
struct PerformanceMeasureOptions {
    ScriptValue detail() const
    {
        return m_detail;
    }
    void setDetail(ScriptValue value)
    {
        m_detail = value;
        m_hasDetail = true;
    }
    const DOMStringOrdouble& start() const
    {
        return m_start;
    }
    const DOMStringOrdouble& end() const
    {
        return m_end;
    }
    double duration() const
    {
        return m_duration.valueOr(0);
    }
    bool hasDuration() const
    {
        return m_duration.hasValue();
    }
    bool hasDetail() const
    {
        return m_hasDetail;
    }
    void setStart(const DOMStringOrdouble& value)
    {
        m_start = value;
    }
    void setEnd(const DOMStringOrdouble& value)
    {
        m_end = value;
    }
    void setDuration(double value)
    {
        m_duration = value;
    }

private:
    DOMStringOrdouble m_start;
    DOMStringOrdouble m_end;
    Optional<double> m_duration;
    bool m_hasDetail{ false };
    ScriptValue m_detail{ scriptNull() };
};

class PerformanceMeasure final : public PerformanceUserTimingEntry {
public:
    PerformanceMeasure(ExecutionContext* context, String* name, double start,
                       double end, ScriptValue detail);
    DECLARE_SCRIPT_BINDING_REQUIRED_FUNCTIONS(PerformanceMeasure)
};
} // namespace Starfish
#endif
