/*
 * Copyright (c) 2020-present Samsung Electronics Co., Ltd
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

#ifndef __StarfishPerformanceClock__
#define __StarfishPerformanceClock__

#include <chrono>

namespace Starfish {

// High Resolution Time uses a shared monotonic clock with an estimated Unix
// epoch. Sampling the wall clock once keeps subsequent clock changes out of
// elapsed times, while windows and workers retain comparable time origins.
// https://www.w3.org/TR/hr-time-3/#sec-time-origin
inline uint64_t performanceClockMicroseconds()
{
    using namespace std::chrono;
    static const auto epochOffset =
        duration_cast<microseconds>(system_clock::now().time_since_epoch()) -
        duration_cast<microseconds>(steady_clock::now().time_since_epoch());
    auto now = epochOffset + duration_cast<microseconds>(
                                 steady_clock::now().time_since_epoch());
    return static_cast<uint64_t>(now.count());
}

// Starfish uses the 100 microsecond resolution permitted for all globals.
inline uint64_t coarsePerformanceMicroseconds(uint64_t us)
{
    return us - us % 100;
}
} // namespace Starfish

#endif
