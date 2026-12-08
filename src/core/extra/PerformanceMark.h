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

#ifndef __StarfishPerformanceMark__
#define __StarfishPerformanceMark__
#include "core/extra/PerformanceEntry.h"

namespace Starfish {
struct PerformanceMarkOptions {
    ScriptValue detail() const
    {
        return m_detail;
    }
    void setDetail(ScriptValue value)
    {
        m_detail = value;
    }
    double startTime() const
    {
        return m_startTime.valueOr(0);
    }
    bool hasStartTime() const
    {
        return m_startTime.hasValue();
    }
    void setStartTime(double value)
    {
        m_startTime = value;
    }

private:
    Optional<double> m_startTime;
    ScriptValue m_detail{ scriptNull() };
};

class PerformanceMark final : public PerformanceUserTimingEntry {
public:
    PerformanceMark(ExecutionContext* context, String* name,
                    const PerformanceMarkOptions& options = {});
    DECLARE_SCRIPT_BINDING_REQUIRED_FUNCTIONS(PerformanceMark)
};
} // namespace Starfish
#endif
