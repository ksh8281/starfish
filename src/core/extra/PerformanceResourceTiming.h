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

#ifndef __StarfishPerformanceResourceTiming__
#define __StarfishPerformanceResourceTiming__

#include "core/extra/PerformanceEntry.h"
#include "platform/network/http/ResourceTimingInfo.h"

namespace Starfish {

class PerformanceResourceTiming : public PerformanceEntry {
public:
    PerformanceResourceTiming(ExecutionContext* context, String* name,
                              String* entryType, String* initiator,
                              double start, double end,
                              const ResourceTimingInfo& timing);

    DECLARE_SCRIPT_BINDING_REQUIRED_FUNCTIONS(PerformanceResourceTiming)
    String* initiatorType() const
    {
        return m_initiator;
    }
    String* deliveryType() const;
    String* nextHopProtocol() const;
    double workerStart() const
    {
        return 0;
    }
    double redirectStart() const;
    double redirectEnd() const;
    double fetchStart() const;
    double domainLookupStart() const;
    double domainLookupEnd() const;
    double connectStart() const;
    double connectEnd() const;
    double secureConnectionStart() const;
    double requestStart() const;
    double responseStart() const;
    double responseEnd() const
    {
        return m_end;
    }
    uint64_t transferSize() const;
    uint64_t encodedBodySize() const;
    uint64_t decodedBodySize() const;
    uint16_t responseStatus() const;
    ScriptObject toJSON();

protected:
    virtual double initialFetchStart() const
    {
        return startTime();
    }
    void setResponseTiming(double end, const ResourceTimingInfo& timing);
    ResourceTimingInfo m_timing;

private:
    double phase(double offset) const;
    String* m_initiator;
    double m_end;
};
} // namespace Starfish
#endif
