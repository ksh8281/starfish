/*
 * Copyright (c) 2026-present Samsung Electronics Co., Ltd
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

#ifndef __StarfishPerformanceObserverEntryList__
#define __StarfishPerformanceObserverEntryList__

#include "core/extra/PerformanceEntry.h"

namespace Starfish {

class PerformanceObserverEntryList final : public ScriptWrappable {
public:
    PerformanceObserverEntryList(ScriptBindingInstance* instance,
                                 GCVector<PerformanceEntry*>&& entries);
    DECLARE_SCRIPT_BINDING_REQUIRED_FUNCTIONS(PerformanceObserverEntryList)
    const GCVector<PerformanceEntry*>& getEntries() const
    {
        return m_entries;
    }
    GCVector<PerformanceEntry*> getEntriesByType(String* type) const;
    GCVector<PerformanceEntry*> getEntriesByName(
        String* name, Optional<String*> type = {}) const;

private:
    ScriptBindingInstance* m_instance;
    GCVector<PerformanceEntry*> m_entries;
};

} // namespace Starfish

#endif
