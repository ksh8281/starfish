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

#ifndef __StarfishPerformance__
#define __StarfishPerformance__

#include "core/dom/EventTarget.h"
#include "core/extra/PerformanceResourceTiming.h"
#include "PerformanceEntry.h"
#include "core/extra/PerformanceTiming.h"

namespace Starfish {

class DOMStringOrdouble;
class DOMStringOrPerformanceMeasureOptions;
struct PerformanceMarkOptions;
class PerformanceMark;
class PerformanceMeasure;
class PerformanceObserver;
class PerformanceTiming;
class PerformanceNavigationTiming;

class Performance : public EventTarget {
    Performance(ExecutionContext* executionContext);

public:
    double now();
    double timeOrigin();
    PerformanceTiming* timing()
    {
        STARFISH_ASSERT(m_legacyTiming);
        return m_legacyTiming.value();
    }

    // Performance Timeline API
    // https://w3c.github.io/performance-timeline/
    GCVector<PerformanceEntry*> getEntries();
    GCVector<PerformanceEntry*> getEntriesByType(String* entryType);
    GCVector<PerformanceEntry*> getEntriesByName(
        String* name, Optional<String*> entryType = Optional<String*>());

    // User Timing API - mark and measure
    PerformanceMark* mark(String* name);
    PerformanceMark* mark(String* name, const PerformanceMarkOptions& options);
    PerformanceMeasure* measure(String* name);
    PerformanceMeasure* measure(
        String* name,
        const DOMStringOrPerformanceMeasureOptions& startOrOptions,
        Optional<String*> endMark = {});
    Optional<double> legacyTimingValue(String* name) const;
    void identifyEntry(PerformanceEntry* entry);
    void clearMarks(Optional<String*> markName = Optional<String*>());
    void clearMeasures(Optional<String*> measureName = Optional<String*>());
    void clearResourceTimings();
    void setResourceTimingBufferSize(uint32_t maxSize)
    {
        m_resourceCapacity = maxSize;
    }
    uint64_t droppedResourceEntries() const
    {
        return m_droppedResources;
    }
    EventListener* onresourcetimingbufferfull();
    void setOnresourcetimingbufferfull(EventListener* listener);
    void recordResource(String* name, String* initiator, double start,
                        double end, const ResourceTimingInfo& timing);
#ifdef STARFISH_WEBWORKER_NOT_HOST
    void finishNavigation();
    PerformanceNavigationTiming* navigationEntry() const
    {
        return m_navigation.value();
    }
    void setNavigationType(String* type);
#endif

    static Performance* forContext(ExecutionContext* context);
    ScriptObject supportedEntryTypes(Escargot::ExecutionStateRef* state);
    void registerObserver(PerformanceObserver* observer);
    void unregisterObserver(PerformanceObserver* observer);
    void queueObserverTask();

    // Add entry to performance buffer
    void addEntry(PerformanceEntry* entry);

    // toJSON
    ScriptObject toJSON();

    static Performance* create(ExecutionContext* executionContext)
    {
        return new Performance(executionContext);
    }

    virtual void init(ScriptBindingInstance* instance,
                      void* domObjectPointer) override;
    virtual bool isPerformance() const override;
    virtual ExecutionContext* executionContext() const override
    {
        return m_executionContext;
    }

private:
    struct ObserverRegistry : public gc {
        GCVector<PerformanceObserver*> observers;
        Optional<ScriptObject> supportedEntryTypes;
        bool taskQueued{ false };
    };
    ObserverRegistry& observerRegistry();
    Optional<ObserverRegistry*> m_observerRegistry;
    ExecutionContext* m_executionContext;
    void notifyObservers(PerformanceEntry* entry);
    void enqueueResource(PerformanceEntry* entry);
    void drainSecondaryResourceBuffer();
    double markTimestamp(String* name);
    double markTimestamp(const DOMStringOrdouble& value);
    uint64_t nextEntryId();
    Optional<PerformanceTiming*> m_legacyTiming;
    Optional<PerformanceNavigationTiming*> m_navigation;
    uint64_t m_lastEntryId;
    uint64_t m_droppedResources{ 0 };
    uint32_t m_resourceCount{ 0 };
    uint32_t m_resourceCapacity{ 250 };
    struct SecondaryBuffer : public gc {
        GCVector<PerformanceEntry*> entries;
    };
    Optional<SecondaryBuffer*> m_secondaryBuffer;
    GCVector<PerformanceEntry*> m_entries;
};

} // namespace Starfish

#endif
