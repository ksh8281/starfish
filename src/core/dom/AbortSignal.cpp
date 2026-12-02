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
#include "Starfish.h"
#include "core/dom/AbortSignal.h"
#include "binding/ScriptBindingInstance.h"
#include "binding/ScriptEngineInstance.h"
#include "core/dom/DOMException.h"
#include "core/dom/Event.h"
#include <EscargotPublic.h>

namespace Starfish {

AbortSignal::AbortSignal(ExecutionContext* executionContext)
    : EventTargetWithExecutionContext(executionContext)
    , m_reason(scriptUndefined())
{
}

void AbortSignal::postInit(ScriptBindingInstance* instance)
{
    Escargot::Evaluator::execute(
        instance->scriptContext(),
        [](Escargot::ExecutionStateRef* state, ScriptBindingInstance* instance,
           AbortSignal* signal) -> Escargot::ValueRef* {
            instance->engineInstance()->registerAbortSignal(
                state, signal->scriptObject());
            return scriptUndefined();
        },
        instance, this);
}

class AbortableEventListener final : public EventListener {
public:
    AbortableEventListener(AbortSignal* signal, EventTarget* target,
                           const String* type, ScriptValue callback,
                           bool capture)
        : EventListener(callback, false, capture, true)
        , signal(signal)
        , target(target)
        , type(type)
    {
    }
    AbortSignal* signal;
    EventTarget* target;
    const String* type;
};

void EventListener::markRemoved()
{
    m_removed = true;
    if (m_hasSignal) {
        static_cast<AbortableEventListener*>(this)->signal->detachListener(
            this);
    }
}

void AbortSignal::addListener(EventTarget* target, const String* type,
                              ScriptValue callback, bool capture, bool once,
                              Optional<bool> passive)
{
    if (aborted()) {
        return;
    }
    auto* listener =
        new AbortableEventListener(this, target, type, callback, capture);
    listener->setOnce(once);
    if (!target->addEventListener(type, listener, capture, passive)) {
        return;
    }
    // The signal's abort steps must not keep a detached target or callback
    // alive. https://dom.spec.whatwg.org/#abortsignal-garbage-collection
    if (!m_listenerLinks) {
        m_listenerLinks = new GCVector<void**>();
    } else if (m_listenerLinks->size() == m_listenerLinks->capacity()) {
        m_listenerLinks->erase(
            std::remove_if(m_listenerLinks->begin(), m_listenerLinks->end(),
                           [](void** link) { return !*link; }),
            m_listenerLinks->end());
    }
    auto** link = static_cast<void**>(GC_MALLOC_ATOMIC(sizeof(void*)));
    *link = reinterpret_cast<void*>(GC_HIDE_POINTER(listener));
    int result = GC_GENERAL_REGISTER_DISAPPEARING_LINK(link, listener);
    STARFISH_RELEASE_ASSERT(result == GC_SUCCESS);
    m_listenerLinks->push_back(link);
}

void AbortSignal::detachListener(EventListener* listener)
{
    if (!m_listenerLinks) {
        return;
    }
    auto* hidden = reinterpret_cast<void*>(GC_HIDE_POINTER(listener));
    for (auto it = m_listenerLinks->begin(); it != m_listenerLinks->end();
         ++it) {
        if (**it == hidden) {
            GC_unregister_disappearing_link(*it);
            m_listenerLinks->erase(it);
            if (m_listenerLinks->empty()) {
                m_listenerLinks = NullOption;
            }
            return;
        }
    }
}

static void* GC_CALLBACK revealListener(void* data)
{
    auto* hidden = *static_cast<void**>(data);
    return hidden
               ? GC_REVEAL_POINTER(reinterpret_cast<GC_hidden_pointer>(hidden))
               : nullptr;
}

bool AbortSignal::aborted() const
{
    return !m_reason->isUndefined();
}

void AbortSignal::setAbortReason(ScriptValue reason)
{
    // https://dom.spec.whatwg.org/#abortsignal-abort-reason
    // Only undefined selects the default exception; null is a valid reason.
    m_reason =
        reason->isUndefined()
            ? (new DOMException(executionContext(), DOMException::ABORT_ERR))
                  ->scriptValue()
            : reason;
}

AbortSignal* AbortSignal::abort(ExecutionContext* executionContext,
                                ScriptValue reason)
{
    auto signal = new AbortSignal(executionContext);
    // A signal created already aborted must not dispatch an abort event.
    signal->setAbortReason(reason);
    return signal;
}

void AbortSignal::signalAbort(ScriptValue reason)
{
    if (aborted()) {
        return;
    }
    setAbortReason(reason);
    if (m_listenerLinks) {
        auto* links = m_listenerLinks.value();
        m_listenerLinks = NullOption;
        for (auto** link : *links) {
            Optional<AbortableEventListener*> listener =
                static_cast<AbortableEventListener*>(
                    GC_call_with_alloc_lock(revealListener, link));
            if (listener) {
                GC_unregister_disappearing_link(link);
                listener->target->removeEventListener(
                    listener->type, listener.value(), listener->capture());
            }
        }
    }
    // Abort listeners must observe that the registered abort steps already ran.
    // https://dom.spec.whatwg.org/#run-the-abort-steps
    dispatchEventByUA(
        new Event(executionContext(), staticStrings()->m_abort.localName()));
}

void AbortSignal::throwIfAborted()
{
    if (aborted()) {
        throwScriptException(scriptBindingInstance(), m_reason);
    }
}

EventListener* AbortSignal::onabort()
{
    return attributeEventListener(staticStrings()->m_abort);
}

void AbortSignal::setOnabort(EventListener* listener)
{
    if (listener) {
        setAttributeEventListener(staticStrings()->m_abort, listener);
    } else {
        clearAttributeEventListener(staticStrings()->m_abort);
    }
}

} // namespace Starfish
