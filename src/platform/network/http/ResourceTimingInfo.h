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

#ifndef __StarfishResourceTimingInfo__
#define __StarfishResourceTimingInfo__

namespace Starfish {

// Network phases are milliseconds from the beginning of the curl transfer.
// The resource entry converts them to the initiating global's time origin.
struct ResourceTimingInfo {
    double networkStart{ 0 };
    double dnsEnd{ 0 };
    double tcpEnd{ 0 };
    double tlsEnd{ 0 };
    double sendStart{ 0 };
    double headersStart{ 0 };
    double redirectsEnd{ 0 };
    uint64_t encodedBytes{ 0 };
    uint64_t decodedBytes{ 0 };
    uint16_t status{ 0 };
    uint16_t redirects{ 0 };
    enum class Protocol : uint8_t { Unknown, HTTP10, HTTP11, HTTP2, HTTP3 };
    Protocol protocol{ Protocol::Unknown };
    bool timingAllowed{ false };
    bool bodyInfoAllowed{ false };
    bool localCache{ false };
    bool validatedCache{ false };
};
} // namespace Starfish
#endif
