/*
 * Copyright (c) 2023-present Samsung Electronics Co., Ltd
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
#include "binding/ScriptBindingInstance.h"
#include "binding/ScriptEngineInstance.h"
#include "core/dom/AbortSignal.h"
#include "core/dom/DOMException.h"
#include "core/dom/EventTargetWithExecutionContext.h"
#include <EscargotPublic.h>

using namespace Escargot;

namespace Starfish {

static ValueRef* updateEventListener(ExecutionStateRef* state,
                                     ValueRef* thisValue, size_t argc,
                                     ValueRef** argv, bool add)
{
    GENERATE_THIS_AND_CHECK_TYPE(EventTarget);
    if (argc < 2) {
        THROW_EXCEPTION("Expected an event type and a listener");
    }
    auto* type = toBrowserString(state, argv[0]);
    if (!argv[1]->isUndefinedOrNull() && !argv[1]->isObject()) {
        THROW_EXCEPTION("Expected an event listener object");
    }
    bool capture = false;
    bool once = false;
    Optional<bool> passive;
    Optional<AbortSignal*> signal;
    if (argc > 2 && argv[2]->isObject()) {
        // Web IDL reads inherited dictionary members first. Removal only
        // consumes EventListenerOptions, even if the same object is reused.
        auto* options = argv[2]->asObject();
        capture = options->get(state, StringRef::createFromASCII("capture"))
                      ->toBoolean(state);
        if (add) {
            once = options->get(state, StringRef::createFromASCII("once"))
                       ->toBoolean(state);
            auto* passiveValue =
                options->get(state, StringRef::createFromASCII("passive"));
            if (!passiveValue->isUndefined()) {
                passive = passiveValue->toBoolean(state);
            }
            auto* signalValue =
                options->get(state, StringRef::createFromASCII("signal"));
            if (!signalValue->isUndefined()) {
                auto* engine = fetchScriptBindingInstance(state->context())
                                   ->engineInstance();
                if (!signalValue->isObject() ||
                    !engine->isAbortSignal(state, signalValue->asObject())) {
                    THROW_EXCEPTION("Expected an AbortSignal");
                }
                signal = static_cast<AbortSignal*>(
                    signalValue->asObject()->extraData());
            }
        }
    } else if (argc > 2) {
        capture = argv[2]->toBoolean(state);
    }
    if (argv[1]->isUndefinedOrNull()) {
        return scriptUndefined();
    }
    if (signal) {
        signal->addListener(originalObj, type, argv[1], capture, once, passive);
    } else {
        auto* listener = EventListener::toEventListener(argv[1]);
        if (add) {
            listener->setOnce(once);
            originalObj->addEventListener(type, listener, capture, passive);
        } else {
            originalObj->removeEventListener(type, listener, capture);
        }
    }
    return scriptUndefined();
}

ValueRef* addEventListenerEventTargetFunction(ExecutionStateRef* state,
                                              ValueRef* thisValue, size_t argc,
                                              ValueRef** argv, bool)
{
    return updateEventListener(state, thisValue, argc, argv, true);
}

ValueRef* removeEventListenerEventTargetFunction(ExecutionStateRef* state,
                                                 ValueRef* thisValue,
                                                 size_t argc, ValueRef** argv,
                                                 bool)
{
    return updateEventListener(state, thisValue, argc, argv, false);
}

ValueRef* eventtargetConstructor(ExecutionStateRef* state, ValueRef* thisValue,
                                 size_t argc, ValueRef** argv,
                                 OptionalRef<ObjectRef> newTarget)
{
    if (!newTarget) {
        COMPOSE_MESSAGE(msg, CALLED_CONSTRUCTOR_WITHOUT_NEW, "EventTarget");
        THROW_EXCEPTION(msg);
    }

    EventTargetWithExecutionContext* eventTargetWithExecutionContext = nullptr;
    ExecutionContext* exeuctionContext =
        fetchExecutionContext(state->context());
    ScriptBindingInstance* instance =
        fetchScriptBindingInstance(state->context());

    eventTargetWithExecutionContext =
        new EventTargetWithExecutionContext(exeuctionContext);

    if (newTarget.value() != instance->fnEventTarget()) {
        ValueRef* proto = ValueRef::createUndefined();
        if (newTarget->isFunctionObject()) {
            proto = newTarget->asFunctionObject()->getFunctionPrototype(state);
        } else {
            proto = newTarget->get(state, scriptStringPrototype(instance));
        }
        eventTargetWithExecutionContext->scriptObject()->setPrototype(state,
                                                                      proto);
    }

    return eventTargetWithExecutionContext->scriptValue();
}

} // namespace Starfish
