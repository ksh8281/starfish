/*
 * Copyright (c) 2022-present Samsung Electronics Co., Ltd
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
#include "core/extra/PerformanceTiming.h"
#include "core/extra/PerformanceTimingNames.h"
#include "core/extra/Performance.h"
#include "core/extra/PerformanceNavigationTiming.h"
#include "core/dom/ExecutionContext.h"

namespace Starfish {

PerformanceTiming::PerformanceTiming(ExecutionContext* executionContext)
    : ScriptWrappable(this)
    , m_context(executionContext)
    , m_requestStart(0)
    , m_responseStart(0)
    , m_responseEnd(0)
    , m_domContentLoadedEventStart(0)
    , m_domContentLoadedEventEnd(0)
    , m_loadEventStart(0)
    , m_loadEventEnd(0)
{
}

ScriptBindingInstance* PerformanceTiming::scriptBindingInstance()
{
    return m_context->scriptBindingInstance();
}
double PerformanceTiming::navigationStart() const
{
    return m_context->createdTick() / 1000;
}

double PerformanceTiming::epochTimestamp(double relative) const
{
    return std::floor(m_context->createdTick() / 1000.0 + relative);
}

double PerformanceTiming::fetchStart() const
{
    auto* navigation = Performance::forContext(m_context)->navigationEntry();
    double time = navigation->fetchStart();
    return time ? epochTimestamp(time) : m_requestStart;
}
double PerformanceTiming::domainLookupStart() const
{
    auto* navigation = Performance::forContext(m_context)->navigationEntry();
    double time = navigation->domainLookupStart();
    return time ? epochTimestamp(time) : m_requestStart;
}
double PerformanceTiming::domainLookupEnd() const
{
    auto* navigation = Performance::forContext(m_context)->navigationEntry();
    double time = navigation->domainLookupEnd();
    return time ? epochTimestamp(time) : m_requestStart;
}
double PerformanceTiming::connectStart() const
{
    auto* navigation = Performance::forContext(m_context)->navigationEntry();
    double time = navigation->connectStart();
    return time ? epochTimestamp(time) : m_requestStart;
}
double PerformanceTiming::connectEnd() const
{
    auto* navigation = Performance::forContext(m_context)->navigationEntry();
    double time = navigation->connectEnd();
    return time ? epochTimestamp(time) : m_requestStart;
}
double PerformanceTiming::secureConnectionStart() const
{
    auto* navigation = Performance::forContext(m_context)->navigationEntry();
    double time = navigation->secureConnectionStart();
    return time ? epochTimestamp(time) : 0;
}
double PerformanceTiming::redirectStart() const
{
    auto* navigation = Performance::forContext(m_context)->navigationEntry();
    double time = navigation->redirectStart();
    return time ? epochTimestamp(time) : 0;
}
double PerformanceTiming::redirectEnd() const
{
    auto* navigation = Performance::forContext(m_context)->navigationEntry();
    double time = navigation->redirectEnd();
    return time ? epochTimestamp(time) : 0;
}
double PerformanceTiming::unloadEventStart() const
{
    auto* navigation = Performance::forContext(m_context)->navigationEntry();
    double time = navigation->unloadEventStart();
    return time ? epochTimestamp(time) : 0;
}
double PerformanceTiming::unloadEventEnd() const
{
    auto* navigation = Performance::forContext(m_context)->navigationEntry();
    double time = navigation->unloadEventEnd();
    return time ? epochTimestamp(time) : 0;
}
double PerformanceTiming::requestStart() const
{
    auto* navigation = Performance::forContext(m_context)->navigationEntry();
    double time = navigation->requestStart();
    return time ? epochTimestamp(time) : m_requestStart;
}
double PerformanceTiming::responseStart() const
{
    auto* navigation = Performance::forContext(m_context)->navigationEntry();
    double time = navigation->responseStart();
    return time ? epochTimestamp(time) : m_responseStart;
}
struct TimingAttribute {
    const char* name;
    double (PerformanceTiming::*read)() const;
};

#define TIMING_ATTRIBUTE(name) { #name, &PerformanceTiming::name },
static constexpr TimingAttribute timingAttributes[] = {
    STARFISH_LEGACY_TIMING_ATTRIBUTES(TIMING_ATTRIBUTE)
};
#undef TIMING_ATTRIBUTE

Optional<double> PerformanceTiming::namedTimestamp(String* name) const
{
    for (const auto& attribute : timingAttributes) {
        if (name->equals(attribute.name, strlen(attribute.name)))
            return (this->*attribute.read)();
    }
    return {};
}
ScriptObject PerformanceTiming::toJSON()
{
    auto* instance = scriptBindingInstance();
    auto* result = createEmptyScriptObject(instance);
    for (const auto& attribute : timingAttributes) {
        setScriptObjectProperty(
            instance, result,
            createScriptValue(String::createASCIIStringWithNoCopy(
                attribute.name, strlen(attribute.name))),
            createScriptValue((this->*attribute.read)()));
    }
    return result;
}
} // namespace Starfish
