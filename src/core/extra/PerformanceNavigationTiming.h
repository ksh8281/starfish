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

#ifndef __StarfishPerformanceNavigationTiming__
#define __StarfishPerformanceNavigationTiming__
#include "core/extra/PerformanceResourceTiming.h"
#include "core/extra/PerformanceTiming.h"
namespace Starfish {
struct PreviousDocumentTiming;
class WebOrigin;
class PerformanceNavigationTiming final : public PerformanceResourceTiming {
public:
    PerformanceNavigationTiming(ExecutionContext* context,
                                PerformanceTiming* timing);
    DECLARE_SCRIPT_BINDING_REQUIRED_FUNCTIONS(PerformanceNavigationTiming)
    void updateResponse(double start, double end,
                        const ResourceTimingInfo& timing)
    {
        m_initialFetchStart = start;
        setResponseTiming(end, timing);
    }
    double unloadEventStart() const;
    double unloadEventEnd() const;
    void setPreviousDocument(const PreviousDocumentTiming& previous);
    double duration() const override
    {
        return loadEventEnd();
    }
    String* type() const
    {
        return m_type;
    }
    void setType(String* type)
    {
        m_type = type;
    }
    uint16_t redirectCount() const
    {
        return m_timing.bodyInfoAllowed ? m_timing.redirects : 0;
    }
    double domInteractive() const
    {
        return relative(m_legacy->domInteractive());
    }
    double domContentLoadedEventStart() const
    {
        return relative(m_legacy->domContentLoadedEventStart());
    }
    double domContentLoadedEventEnd() const
    {
        return relative(m_legacy->domContentLoadedEventEnd());
    }
    double domComplete() const
    {
        return relative(m_legacy->domComplete());
    }
    double loadEventStart() const
    {
        return relative(m_legacy->loadEventStart());
    }
    double loadEventEnd() const
    {
        return relative(m_legacy->loadEventEnd());
    }
    ScriptObject toJSON();

private:
    double relative(double absolute) const
    {
        return absolute ? std::max(0.0, absolute - m_origin) : 0;
    }
    double initialFetchStart() const override
    {
        return m_initialFetchStart;
    }
    double m_initialFetchStart{ 0 };
    bool mayExposeUnload() const;
    struct UnloadTiming : public gc {
        WebOrigin* origin;
        double start;
        double end;
    };
    Optional<UnloadTiming*> m_unload;
    double m_origin;
    PerformanceTiming* m_legacy;
    String* m_type;
};
} // namespace Starfish
#endif
