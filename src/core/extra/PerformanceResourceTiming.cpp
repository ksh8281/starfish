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
#include "core/extra/PerformanceResourceTiming.h"

namespace Starfish {

PerformanceResourceTiming::PerformanceResourceTiming(
    ExecutionContext* context, String* name, String* entryType,
    String* initiator, double start, double end,
    const ResourceTimingInfo& timing)
    : PerformanceEntry(context)
    , m_timing(timing)
    , m_initiator(initiator)
    , m_end(end)
{
    setName(name);
    setEntryType(entryType);
    setStartTime(start);
    setDuration(end - start);
}

ScriptBindingInstance* PerformanceResourceTiming::scriptBindingInstance()
{
    return PerformanceEntry::scriptBindingInstance();
}

void PerformanceResourceTiming::setResponseTiming(
    double end, const ResourceTimingInfo& timing)
{
    m_end = end;
    m_timing = timing;
}

String* PerformanceResourceTiming::deliveryType() const
{
    return m_timing.timingAllowed &&
                   (m_timing.localCache || m_timing.validatedCache)
               ? String::createASCIIStringWithNoCopy("cache")
               : String::emptyString;
}

String* PerformanceResourceTiming::nextHopProtocol() const
{
    if (m_timing.timingAllowed) {
        switch (m_timing.protocol) {
        case ResourceTimingInfo::Protocol::HTTP10:
            return String::createASCIIStringWithNoCopy("http/1.0");
        case ResourceTimingInfo::Protocol::HTTP11:
            return String::createASCIIStringWithNoCopy("http/1.1");
        case ResourceTimingInfo::Protocol::HTTP2:
            return String::createASCIIStringWithNoCopy("h2");
        case ResourceTimingInfo::Protocol::HTTP3:
            return String::createASCIIStringWithNoCopy("h3");
        default:
            break;
        }
    }
    return String::emptyString;
}

double PerformanceResourceTiming::phase(double offset) const
{
    return std::min(m_end,
                    std::max(fetchStart(), m_timing.networkStart + offset));
}
double PerformanceResourceTiming::redirectStart() const
{
    return m_timing.timingAllowed && m_timing.redirects ? initialFetchStart()
                                                        : 0;
}
double PerformanceResourceTiming::redirectEnd() const
{
    return m_timing.timingAllowed && m_timing.redirects ? fetchStart() : 0;
}
double PerformanceResourceTiming::fetchStart() const
{
    return m_timing.timingAllowed && m_timing.redirects
               ? std::min(m_end, m_timing.networkStart + m_timing.redirectsEnd)
               : initialFetchStart();
}
double PerformanceResourceTiming::domainLookupStart() const
{
    return m_timing.timingAllowed ? fetchStart() : 0;
}
double PerformanceResourceTiming::domainLookupEnd() const
{
    return m_timing.timingAllowed ? phase(m_timing.dnsEnd) : 0;
}
double PerformanceResourceTiming::connectStart() const
{
    return domainLookupEnd();
}
double PerformanceResourceTiming::connectEnd() const
{
    return m_timing.timingAllowed
               ? std::max(connectStart(),
                          phase(std::max(m_timing.tcpEnd, m_timing.tlsEnd)))
               : 0;
}
double PerformanceResourceTiming::secureConnectionStart() const
{
    return m_timing.timingAllowed && m_timing.tlsEnd > 0
               ? phase(m_timing.tcpEnd)
               : 0;
}
double PerformanceResourceTiming::requestStart() const
{
    return m_timing.timingAllowed
               ? std::max(connectEnd(), phase(m_timing.sendStart))
               : 0;
}
double PerformanceResourceTiming::responseStart() const
{
    return m_timing.timingAllowed
               ? std::max(requestStart(), phase(m_timing.headersStart))
               : 0;
}
uint64_t PerformanceResourceTiming::transferSize() const
{
    return !m_timing.timingAllowed || m_timing.localCache
               ? 0
               : 300 + (m_timing.validatedCache ? 0 : encodedBodySize());
}
uint64_t PerformanceResourceTiming::encodedBodySize() const
{
    return m_timing.bodyInfoAllowed ? m_timing.encodedBytes : 0;
}
uint64_t PerformanceResourceTiming::decodedBodySize() const
{
    return m_timing.bodyInfoAllowed ? m_timing.decodedBytes : 0;
}
uint16_t PerformanceResourceTiming::responseStatus() const
{
    return m_timing.bodyInfoAllowed ? m_timing.status : 0;
}
ScriptObject PerformanceResourceTiming::toJSON()
{
    auto* result = PerformanceEntry::toJSON();
    auto* instance = scriptBindingInstance();
    auto add = [&](const char* name, ScriptValue value) {
        setScriptObjectProperty(
            instance, result,
            createScriptValue(
                String::createASCIIStringWithNoCopy(name, strlen(name))),
            value);
    };
    add("initiatorType", createScriptValue(initiatorType()));
    add("deliveryType", createScriptValue(deliveryType()));
    add("nextHopProtocol", createScriptValue(nextHopProtocol()));
    add("workerStart", createScriptValue(workerStart()));
    add("redirectStart", createScriptValue(redirectStart()));
    add("redirectEnd", createScriptValue(redirectEnd()));
    add("fetchStart", createScriptValue(fetchStart()));
    add("domainLookupStart", createScriptValue(domainLookupStart()));
    add("domainLookupEnd", createScriptValue(domainLookupEnd()));
    add("connectStart", createScriptValue(connectStart()));
    add("connectEnd", createScriptValue(connectEnd()));
    add("secureConnectionStart", createScriptValue(secureConnectionStart()));
    add("requestStart", createScriptValue(requestStart()));
    add("responseStart", createScriptValue(responseStart()));
    add("responseEnd", createScriptValue(responseEnd()));
    add("transferSize", createScriptValue(static_cast<double>(transferSize())));
    add("encodedBodySize",
        createScriptValue(static_cast<double>(encodedBodySize())));
    add("decodedBodySize",
        createScriptValue(static_cast<double>(decodedBodySize())));
    add("responseStatus",
        createScriptValue(static_cast<double>(responseStatus())));
    return result;
}
} // namespace Starfish
