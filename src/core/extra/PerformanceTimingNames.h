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

#ifndef __StarfishPerformanceTimingNames__
#define __StarfishPerformanceTimingNames__

// User Timing reserves the names of the legacy PerformanceTiming attributes.
#define STARFISH_LEGACY_TIMING_ATTRIBUTES(F) \
    F(navigationStart)                       \
    F(unloadEventStart)                      \
    F(unloadEventEnd)                        \
    F(redirectStart)                         \
    F(redirectEnd)                           \
    F(fetchStart)                            \
    F(domainLookupStart)                     \
    F(domainLookupEnd)                       \
    F(connectStart)                          \
    F(connectEnd)                            \
    F(secureConnectionStart)                 \
    F(requestStart)                          \
    F(responseStart)                         \
    F(responseEnd)                           \
    F(domLoading)                            \
    F(domInteractive)                        \
    F(domContentLoadedEventStart)            \
    F(domContentLoadedEventEnd)              \
    F(domComplete)                           \
    F(loadEventStart)                        \
    F(loadEventEnd)

#endif
