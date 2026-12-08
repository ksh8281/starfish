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

#include "StarfishConfig.h"
#include "core/extra/PerformanceObserverEntryList.h"

namespace Starfish {

PerformanceObserverEntryList::PerformanceObserverEntryList(
    ScriptBindingInstance* instance, GCVector<PerformanceEntry*>&& entries)
    : ScriptWrappable(this)
    , m_instance(instance)
    , m_entries(std::move(entries))
{
    std::stable_sort(m_entries.begin(), m_entries.end(),
                     [](PerformanceEntry* a, PerformanceEntry* b) {
                         return a->startTime() < b->startTime();
                     });
}

ScriptBindingInstance* PerformanceObserverEntryList::scriptBindingInstance()
{
    return m_instance;
}

GCVector<PerformanceEntry*> PerformanceObserverEntryList::getEntriesByType(
    String* type) const
{
    GCVector<PerformanceEntry*> result;
    for (auto* entry : m_entries) {
        if (entry->entryType()->equals(type)) {
            result.push_back(entry);
        }
    }
    return result;
}

GCVector<PerformanceEntry*> PerformanceObserverEntryList::getEntriesByName(
    String* name, Optional<String*> type) const
{
    GCVector<PerformanceEntry*> result;
    for (auto* entry : m_entries) {
        if (entry->name()->equals(name) &&
            (!type || entry->entryType()->equals(type.value()))) {
            result.push_back(entry);
        }
    }
    return result;
}

} // namespace Starfish
