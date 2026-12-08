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
#include "core/extra/PerformanceMark.h"
#include "core/extra/Performance.h"
#include "core/dom/DOMException.h"

namespace Starfish {
PerformanceMark::PerformanceMark(ExecutionContext* context, String* name,
                                 const PerformanceMarkOptions& options)
    : PerformanceUserTimingEntry(context)
{
    setName(name);
    setEntryType(String::createASCIIStringWithNoCopy("mark"));
    auto* performance = Performance::forContext(context);
    if (performance->legacyTimingValue(name))
        throw new DOMException(context, DOMException::SYNTAX_ERR);
    double start =
        options.hasStartTime() ? options.startTime() : performance->now();
    if (!std::isfinite(start) || start < 0)
        throw new DOMException(context, DOMException::SCRIPT_TYPE_ERR,
                               "startTime must be non-negative");
    setStartTime(start);
    setClonedDetail(context, options.detail());
    performance->identifyEntry(this);
}
ScriptBindingInstance* PerformanceMark::scriptBindingInstance()
{
    return PerformanceEntry::scriptBindingInstance();
}
} // namespace Starfish
