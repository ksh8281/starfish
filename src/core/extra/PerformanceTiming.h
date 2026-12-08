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
#if !defined(__StarfishPerformanceTiming__)
#define __StarfishPerformanceTiming__

#include "binding/ScriptWrappable.h"

namespace Starfish {

class PerformanceTiming : public ScriptWrappable {
    friend class Window;
    friend class Document;
    friend class BrowsingContext;
    friend class HTMLResourceClient;
    friend class ResourceLoader;

public:
    PerformanceTiming(ExecutionContext* executionContext);

    DECLARE_SCRIPT_BINDING_REQUIRED_FUNCTIONS(PerformanceTiming)

    Optional<double> namedTimestamp(String* name) const;
    ScriptObject toJSON();
    double navigationStart() const;
    double fetchStart() const;
    double domainLookupStart() const;
    double domainLookupEnd() const;
    double connectStart() const;
    double connectEnd() const;
    double secureConnectionStart() const;
    double redirectStart() const;
    double redirectEnd() const;
    double unloadEventStart() const;
    double unloadEventEnd() const;
    double requestStart() const;
    double responseStart() const;
    double responseEnd() const
    {
        return m_responseEnd;
    }
    double domLoading() const
    {
        return m_requestStart;
    }
    double domComplete() const
    {
        return m_domComplete;
    }
    double domInteractive() const
    {
        return m_domInteractive;
    }
    double domContentLoadedEventStart() const
    {
        return m_domContentLoadedEventStart;
    }
    double domContentLoadedEventEnd() const
    {
        return m_domContentLoadedEventEnd;
    }
    double loadEventStart() const
    {
        return m_loadEventStart;
    }
    double loadEventEnd() const
    {
        return m_loadEventEnd;
    }

private:
    ExecutionContext* m_context;
    double epochTimestamp(double relative) const;
    double m_domComplete{ 0 };
    double m_domInteractive{ 0 };
    double m_requestStart;
    double m_responseStart;
    double m_responseEnd;
    double m_domContentLoadedEventStart;
    double m_domContentLoadedEventEnd;
    double m_loadEventStart;
    double m_loadEventEnd;
};
} // namespace Starfish

#endif
