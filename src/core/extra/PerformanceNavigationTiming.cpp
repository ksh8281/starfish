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
#include "core/extra/PreviousDocumentTiming.h"
#include "core/dom/WebOrigin.h"
#include "platform/loader/ResourceURL.h"
#include "core/extra/PerformanceNavigationTiming.h"
namespace Starfish {
PerformanceNavigationTiming::PerformanceNavigationTiming(
    ExecutionContext* context, PerformanceTiming* timing)
    : PerformanceResourceTiming(
          context, context->urlString(),
          String::createASCIIStringWithNoCopy("navigation"),
          String::createASCIIStringWithNoCopy("navigation"), 0, 0, {})
    , m_origin(context->createdTick() / 1000.0)
    , m_legacy(timing)
    , m_type(String::createASCIIStringWithNoCopy("navigate"))
{
}
void PerformanceNavigationTiming::setPreviousDocument(
    const PreviousDocumentTiming& previous)
{
    if (previous.origin) {
        auto* unload = new UnloadTiming;
        unload->origin = previous.origin.value();
        unload->start =
            (previous.unloadStart - previous.navigationStart) / 1000.0;
        unload->end = (previous.unloadEnd - previous.navigationStart) / 1000.0;
        m_unload = unload;
    }
}

bool PerformanceNavigationTiming::mayExposeUnload() const
{
    // Navigation Timing drops previous-document times across an origin
    // change anywhere in the redirect chain, including TAO-enabled hops.
    // Before an HTTP response commits its origin chain is still unknown.
    return m_unload &&
           (!executionContext()->documentURI()->isHTTPFamilyURL() ||
            m_timing.bodyInfoAllowed) &&
           m_unload->origin->isSameOrigin(executionContext()->webOrigin());
}
double PerformanceNavigationTiming::unloadEventStart() const
{
    return mayExposeUnload() ? m_unload->start : 0;
}
double PerformanceNavigationTiming::unloadEventEnd() const
{
    return mayExposeUnload() ? m_unload->end : 0;
}
ScriptBindingInstance* PerformanceNavigationTiming::scriptBindingInstance()
{
    return PerformanceEntry::scriptBindingInstance();
}
ScriptObject PerformanceNavigationTiming::toJSON()
{
    auto* result = PerformanceResourceTiming::toJSON();
    auto* instance = scriptBindingInstance();
    auto add = [&](const char* name, ScriptValue value) {
        setScriptObjectProperty(
            instance, result,
            createScriptValue(
                String::createASCIIStringWithNoCopy(name, strlen(name))),
            value);
    };
    add("unloadEventStart", createScriptValue(unloadEventStart()));
    add("unloadEventEnd", createScriptValue(unloadEventEnd()));
    add("domInteractive", createScriptValue(domInteractive()));
    add("domContentLoadedEventStart",
        createScriptValue(domContentLoadedEventStart()));
    add("domContentLoadedEventEnd",
        createScriptValue(domContentLoadedEventEnd()));
    add("domComplete", createScriptValue(domComplete()));
    add("loadEventStart", createScriptValue(loadEventStart()));
    add("loadEventEnd", createScriptValue(loadEventEnd()));
    add("type", createScriptValue(type()));
    add("redirectCount",
        createScriptValue(static_cast<double>(redirectCount())));
    return result;
}
} // namespace Starfish
