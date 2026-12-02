/*
 * Copyright (c) 2018-present Samsung Electronics Co., Ltd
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
#include "core/dom/MessagePort.h"
#include "core/dom/MessageEvent.h"
#include "binding/ScriptBindingInstance.h"
#include "core/fetch/Body.h"
#include "core/fetch/stream/ReadableStream.h"
#include "core/dom/DOMException.h"
#include "core/dom/ExecutionContext.h"
#include "core/fetch/stream/ReadableStreamDefaultController.h"
#include "core/fetch/stream/ReadableStreamDefaultReader.h"
#include "core/fetch/stream/ReadableStreamBuffer.h"
#include <EscargotPublic.h>
using namespace Escargot;

namespace Starfish {
namespace {
    enum StreamMessage : unsigned {
        Pull,
        Chunk,
        Close,
        Error,
        Cancel,
        CloneError
    };

    Optional<ScriptValue> sendStreamMessage(MessagePort* port,
                                            StreamMessage type,
                                            ScriptValue value)
    {
        auto* context = port->scriptBindingInstance()->scriptContext();
        auto result = Evaluator::execute(
            context,
            [](ExecutionStateRef* state, MessagePort* port, unsigned type,
               ScriptValue value) -> ValueRef* {
                auto* fields = ValueVectorRef::create();
                fields->pushBack(ValueRef::create(type));
                fields->pushBack(value);
                try {
                    port->postMessage(ArrayObjectRef::create(state, fields));
                } catch (DOMException* error) {
                    state->throwException(error->scriptValue());
                }
                return scriptUndefined();
            },
            port, static_cast<unsigned>(type), value);
        if (result.error.hasValue()) {
            return result.error.value();
        }
        return {};
    }

    struct StreamEndpoint : public gc {
        ReadableStream* stream;
        MessagePort* port;
        bool sender;
        StreamEndpoint(ReadableStream* stream, MessagePort* port, bool sender)
            : stream(stream)
            , port(port)
            , sender(sender)
        {
        }
    };

    void startStreamPort(ReadableStream* stream, MessagePort* port, bool sender)
    {
        auto handler = createScriptFunction(
            port->scriptBindingInstance(), "",
            [](ExecutionStateRef* state, ScriptValue, size_t, ScriptValue* argv,
               bool) -> ScriptValue {
                auto* endpoint = static_cast<StreamEndpoint*>(
                    state->resolveCallee().value()->extraData());
                auto* event = static_cast<MessageEvent*>(
                    argv[0]->asObject()->extraData());
                auto* record = event->data()->asObject();
                auto type = record->getOwnProperty(state, ValueRef::create(0))
                                ->asUInt32();
                auto* value =
                    record->getOwnProperty(state, ValueRef::create(1));
                endpoint->stream->deliverTransferMessage(
                    endpoint->port, endpoint->sender, type, value);
                return scriptUndefined();
            },
            1, true, false);
        handler->asFunctionObject()->setExtraData(
            new StreamEndpoint(stream, port, sender));
        port->addEventListener(String::fromUTF8("message"),
                               EventListener::toEventListener(handler));
        port->start();
    }

    class TransferredStream final : public TransferedPlatformObjectData {
    public:
        explicit TransferredStream(MessagePort* port)
            : portData(static_cast<TransferedMessagePort*>(port->transfer()))
        {
            port->setDetached();
        }
        ScriptWrappable* createTransferReceivingInstance(
            ExecutionContext* context) const override
        {
            return new ReadableStream(context);
        }
#ifdef STARFISH_ENABLE_WORKER
        void prepareForWorkerTransfer(WorkerProxy* sender) override
        {
            portData->prepareForWorkerTransfer(sender);
        }
        void sendQueuedWorkerMessages() override
        {
            portData->sendQueuedWorkerMessages();
        }
#endif
        TransferedMessagePort* portData;
    };
} // namespace

struct ReadableStream::SourceState : public gc {
    Optional<ScriptObject> source;
    Optional<ScriptValue> pull;
    Optional<ScriptValue> cancel;
    Optional<ScriptValue> size;
    Optional<MessagePort*> port;
    GCVector<ScriptValue> chunks;
    GCAtomicVector<double> sizes;
    size_t first = 0;
    double highWaterMark = 1;
    double queueTotalSize = 0;
    bool started = false;
    bool pulling = false;
    bool pullAgain = false;
    bool closeRequested = false;

    void resetQueue()
    {
        chunks.clear();
        sizes.clear();
        first = 0;
        queueTotalSize = 0;
    }
};

// The pipe to the cross-realm writable accepts one write before its peer
// asks for data. Keep that chunk in the sender's realm until demand arrives.
// https://streams.spec.whatwg.org/#rs-transfer
class ReadableStream::TransferSender final : public ReadRequest {
public:
    TransferSender(ReadableStream* stream, MessagePort* port)
        : m_stream(stream)
        , m_port(port)
    {
    }

    void readNext()
    {
        if (!m_finished) {
            m_stream->reader()->readDefaultReadRequest(this);
        }
    }

    void pull()
    {
        m_demand = true;
        flush();
    }

    void chunkSteps(ScriptBindingInstance*, ScriptValue value) override
    {
        m_chunk = value;
        flush();
    }

    void closeSteps(ScriptBindingInstance*, ScriptValue) override
    {
        if (!m_finished) {
            sendStreamMessage(m_port, Close, scriptUndefined());
            finish();
        }
    }

    void errorSteps(ScriptBindingInstance*, ScriptValue reason) override
    {
        if (!m_finished) {
            if (sendStreamMessage(m_port, Error, reason)) {
                sendStreamMessage(m_port, CloneError, scriptUndefined());
            }
            finish();
        }
    }

    void cancel(ScriptValue reason)
    {
        finish();
        m_stream->cancelSource(reason);
    }

private:
    void flush()
    {
        if (m_finished || !m_demand || !m_chunk) {
            return;
        }
        auto value = m_chunk.value();
        m_chunk = NullOption;
        m_demand = false;
        // A chunk getter can synchronously close the source. Its close must
        // follow this message even when serialization invokes user code.
        auto error = sendStreamMessage(m_port, Chunk, value);
        if (error) {
            errorSteps(m_stream->scriptBindingInstance(), error.value());
            m_stream->cancelSource(error.value());
        } else {
            readNext();
        }
    }

    void finish()
    {
        m_finished = true;
        m_chunk = NullOption;
        m_stream->m_transferSender = NullOption;
        m_port->close();
        // Pipe shutdown releases the reader asynchronously, including when
        // the original stream was already closed at the time of transfer.
        enqueueMicrotask(
            m_stream->scriptBindingInstance(),
            [](void* data) {
                static_cast<ReadableStream*>(data)->releaseLock();
            },
            m_stream);
    }

    ReadableStream* m_stream;
    MessagePort* m_port;
    Optional<ScriptValue> m_chunk;
    bool m_demand = false;
    bool m_finished = false;
};

TransferedData* ReadableStream::transfer()
{
    if (locked()) {
        throw new DOMException(executionContext(),
                               DOMException::DATA_CLONE_ERR);
    }
    auto* local = new MessagePort(executionContext());
    auto* remote = new MessagePort(executionContext());
    MessagePort::entangle(local, remote);
    lock();
    auto* sender = new TransferSender(this, local);
    m_transferSender = sender;
    startStreamPort(this, local, true);
    auto* record = new TransferredStream(remote);
    // The pipe can already accept its first write. Registering a read now
    // lets a starting source satisfy both the pipe and its initial pull.
    sender->readNext();
    return record;
}

void ReadableStream::transferReceive(TransferedData* record)
{
    auto* port = new MessagePort(executionContext());
    port->transferReceive(static_cast<TransferredStream*>(record)->portData);
    m_source = new SourceState();
    m_source.value()->port = port;
    m_source.value()->highWaterMark = 0;
    m_source.value()->started = true;
    startStreamPort(this, port, false);
}

void ReadableStream::deliverTransferMessage(MessagePort* port, bool sender,
                                            unsigned type, ScriptValue value)
{
    if (sender) {
        if (!m_transferSender) {
            return;
        }
        if (type == Pull) {
            m_transferSender.value()->pull();
        } else if (type == Cancel) {
            m_transferSender.value()->cancel(value);
        }
    } else if (type == Chunk) {
        if (m_state == Readable) {
            m_source.value()->pulling = false;
            m_source.value()->pullAgain = false;
            controller()->enqueue(value);
        }
    } else if (type == Close || type == Error || type == CloneError) {
        if (type == Close) {
            close();
        } else if (type == CloneError) {
            error((new DOMException(executionContext(),
                                    DOMException::DATA_CLONE_ERR))
                      ->scriptValue());
        } else {
            error(value);
        }
        port->close();
        m_source.value()->port = NullOption;
    }
}

ScriptValue ReadableStream::storedError() const
{
    return m_error ? m_error.value() : scriptUndefined();
}

void ReadableStream::error(ScriptValue reason)
{
    if (m_state != Readable) {
        return;
    }
    m_state = Errored;
    m_error = reason;
    if (m_source) {
        m_source.value()->resetQueue();
    }
    if (m_transferSender) {
        m_transferSender.value()->errorSteps(scriptBindingInstance(), reason);
    }
    m_reader->errorReadRequests(reason);
    // ReadableStreamError marks the reader's closed promise handled, even
    // if script observes the error exclusively through a pending read.
    auto handled = createScriptFunction(
        scriptBindingInstance(), "",
        [](ExecutionStateRef*, ScriptValue, size_t, ScriptValue*,
           bool) -> ScriptValue { return scriptUndefined(); },
        0, true, false);
    m_reader->closed()->then(scriptUndefined(), handled);
    m_reader->closed()->reject(reason);
    for (auto* item : m_pendingBodyPromises) {
        item->promise->reject(reason);
    }
    m_pendingBodyPromises.clear();
}

Optional<double> ReadableStream::desiredSize() const
{
    if (m_state == Errored) {
        return {};
    }
    if (m_state == Closed) {
        return 0.0;
    }
    return m_source ? m_source->highWaterMark - m_source->queueTotalSize : 1.0;
}

bool ReadableStream::enqueueScriptChunk(ScriptValue chunk)
{
    if (!m_source) {
        return false;
    }
    auto* source = m_source.value();
    if (m_state != Readable || source->closeRequested) {
        throwScriptTypeError(scriptBindingInstance(),
                             String::fromUTF8("Stream is not readable"));
        return true;
    }
    if (m_reader->hasReadRequests()) {
        m_reader->fulfillReadRequest(chunk, false);
    } else {
        double size = 1;
        if (source->size) {
            auto result = Evaluator::execute(
                scriptBindingInstance()->scriptContext(),
                [](ExecutionStateRef* state, ScriptValue callback,
                   ScriptValue value) -> ValueRef* {
                    return ValueRef::create(
                        callback->call(state, scriptUndefined(), 1, &value)
                            ->toNumber(state));
                },
                source->size.value(), chunk);
            if (result.error.hasValue()) {
                auto reason = result.error.value();
                error(reason);
                throwScriptException(scriptBindingInstance(), reason);
                return true;
            }
            size = result.result->asNumber();
            if (!(size >= 0) || !std::isfinite(size)) {
                auto reason =
                    scriptRangeError(scriptBindingInstance(),
                                     String::fromUTF8("Invalid chunk size"));
                error(reason);
                throwScriptException(scriptBindingInstance(), reason);
                return true;
            }
            source->sizes.push_back(size);
        }
        source->chunks.push_back(chunk);
        source->queueTotalSize += size;
    }
    pullIfNeeded();
    return true;
}

void ReadableStream::requestChunk(ReadRequest* request)
{
    auto* source = m_source.value();
    if (source->first == source->chunks.size()) {
        m_reader->addDefaultReadRequest(request);
        pullIfNeeded();
        return;
    }
    size_t first = source->first++;
    auto* chunk = source->chunks[first];
    source->chunks[first] = nullptr;
    double size = source->size ? source->sizes[first] : 1;
    source->queueTotalSize = std::max(0.0, source->queueTotalSize - size);
    if (source->first == source->chunks.size()) {
        source->chunks.clear();
        source->sizes.clear();
        source->first = 0;
    } else if (source->first >= 32 &&
               source->first >= source->chunks.size() - source->first) {
        source->chunks.erase(source->chunks.begin(),
                             source->chunks.begin() + source->first);
        if (source->size) {
            source->sizes.erase(source->sizes.begin(),
                                source->sizes.begin() + source->first);
        }
        source->first = 0;
    }
    if (!source->closeRequested) {
        pullIfNeeded();
    }
    request->chunkSteps(scriptBindingInstance(), chunk);
    if (source->chunks.empty() && source->closeRequested) {
        close();
    }
}

void ReadableStream::pullIfNeeded()
{
    auto* source = m_source.value();
    if (!source->started || m_state != Readable || source->closeRequested ||
        (!m_reader->hasReadRequests() &&
         source->highWaterMark <= source->queueTotalSize)) {
        return;
    }
    if (source->pulling) {
        source->pullAgain = true;
        return;
    }
    if (source->port) {
        source->pulling = true;
        sendStreamMessage(source->port.value(), Pull, scriptUndefined());
        return;
    }
    if (!source->pull) {
        return;
    }
    source->pulling = true;
    auto result = Evaluator::execute(
        scriptBindingInstance()->scriptContext(),
        [](ExecutionStateRef* state, SourceState* source,
           ScriptValue controller) -> ValueRef* {
            return source->pull.value()->call(state, source->source.value(), 1,
                                              &controller);
        },
        source, m_controller->scriptValue());
    if (result.error.hasValue()) {
        error(result.error.value());
    } else {
        observeSourceResult(result.result);
    }
}

void ReadableStream::sourceFulfilled()
{
    auto* source = m_source.value();
    if (source->started) {
        source->pulling = false;
        if (!source->pullAgain) {
            return;
        }
        source->pullAgain = false;
    }
    source->started = true;
    pullIfNeeded();
}

void ReadableStream::observeSourceResult(ScriptValue value)
{
    // start and pull may return thenables. Even a synchronous source is
    // observed in a promise reaction, after the constructor/enqueue returns.
    if (!value->isObject()) {
        enqueueMicrotask(
            scriptBindingInstance(),
            [](void* data) {
                static_cast<ReadableStream*>(data)->sourceFulfilled();
            },
            this);
        return;
    }
    auto result = Evaluator::execute(
        scriptBindingInstance()->scriptContext(),
        [](ExecutionStateRef* state, ReadableStream* stream,
           ScriptValue value) -> ValueRef* {
            auto* executor = FunctionObjectRef::create(
                state, FunctionObjectRef::NativeFunctionInfo(
                           AtomicStringRef::emptyAtomicString(),
                           [](ExecutionStateRef* state, ScriptValue, size_t,
                              ScriptValue* argv, bool) -> ValueRef* {
                               auto* value = static_cast<ValueRef*>(
                                   state->resolveCallee().value()->extraData());
                               return argv[0]->call(state, scriptUndefined(), 1,
                                                    &value);
                           },
                           2, true, false));
            executor->setExtraData(value);
            ValueRef* argument = executor;
            auto* promise = state->context()
                                ->globalObject()
                                ->promise()
                                ->construct(state, 1, &argument)
                                ->asPromiseObject();
            auto* fulfilled = stream->createScriptCallback(
                "",
                [](ExecutionStateRef* state, ScriptValue, size_t, ScriptValue*,
                   bool) -> ValueRef* {
                    static_cast<ReadableStream*>(
                        state->resolveCallee().value()->extraData())
                        ->sourceFulfilled();
                    return scriptUndefined();
                },
                1);
            auto* rejected = stream->createScriptCallback(
                "",
                [](ExecutionStateRef* state, ScriptValue, size_t,
                   ScriptValue* argv, bool) -> ValueRef* {
                    static_cast<ReadableStream*>(
                        state->resolveCallee().value()->extraData())
                        ->error(argv[0]);
                    return scriptUndefined();
                },
                1);
            return promise->then(state, fulfilled, rejected);
        },
        this, value);
    if (result.error.hasValue()) {
        error(result.error.value());
    }
}

void ReadableStream::cancelSource(ScriptValue reason)
{
    if (m_state != Readable) {
        return;
    }
    if (m_source) {
        auto* source = m_source.value();
        source->resetQueue();
        if (source->port) {
            auto* port = source->port.value();
            if (sendStreamMessage(port, Cancel, reason)) {
                sendStreamMessage(port, Cancel, scriptUndefined());
            }
            port->close();
            source->port = NullOption;
        } else if (source->cancel) {
            close();
            callScriptFunction(scriptBindingInstance(), source->cancel.value(),
                               &reason, 1, source->source.value());
            return;
        }
    }
    close();
}

ReadableStream::ReadableStream(ExecutionContext* executionContext)
    : ScriptWrappable(this)
    , m_controller(new ReadableStreamDefaultController(executionContext, this))
    , m_reader(new ReadableStreamDefaultReader(executionContext, this))
    , m_streamBuffer(new ReadableStreamBuffer())
    , m_state(State::Readable)
    , m_disturbed(false)
{
}

ReadableStream::ReadableStream(ExecutionContext* executionContext,
                               Optional<ScriptObject> underlyingSource,
                               ScriptValue options)
    : ReadableStream(executionContext)
{
    m_source = new SourceState();
    auto* source = m_source.value();
    source->source = underlyingSource;
    auto result = Evaluator::execute(
        scriptBindingInstance()->scriptContext(),
        [](ExecutionStateRef* state, SourceState* source, ScriptValue options,
           ScriptValue controller) -> ValueRef* {
            auto callback = [state](ObjectRef* object,
                                    const char* key) -> Optional<ScriptValue> {
                auto* value = object->get(
                    state, StringRef::createFromASCII(key, strlen(key)));
                if (value->isUndefined()) {
                    return {};
                }
                if (!value->isCallable()) {
                    state->throwException(TypeErrorObjectRef::create(
                        state, StringRef::createFromASCII(
                                   "Expected a callable stream callback")));
                }
                return value;
            };
            if (!options->isUndefinedOrNull()) {
                if (!options->isObject()) {
                    state->throwException(TypeErrorObjectRef::create(
                        state, StringRef::createFromASCII(
                                   "Expected a queuing strategy")));
                }
                auto* strategy = options->asObject();
                auto* mark = strategy->get(
                    state, StringRef::createFromASCII("highWaterMark"));
                if (!mark->isUndefined()) {
                    source->highWaterMark = mark->toNumber(state);
                }
                source->size = callback(strategy, "size");
            }
            Optional<ScriptValue> start;
            if (source->source) {
                auto* object = source->source.value();
                source->cancel = callback(object, "cancel");
                source->pull = callback(object, "pull");
                start = callback(object, "start");
            }
            if (!(source->highWaterMark >= 0)) {
                state->throwException(RangeErrorObjectRef::create(
                    state,
                    StringRef::createFromASCII("Invalid highWaterMark")));
            }
            return start ? start.value()->call(state, source->source.value(), 1,
                                               &controller)
                         : scriptUndefined();
        },
        source, options, m_controller->scriptValue());
    if (result.error.hasValue()) {
        throwScriptException(scriptBindingInstance(), result.error.value());
    } else {
        observeSourceResult(result.result);
    }
}

void* ReadableStream::operator new(size_t size)
{
    STARFISH_ASSERT(size == sizeof(ReadableStream));
    bool& typeInited = GCDescriptorCache<ReadableStream>::inited;
    GC_descr& descr = GCDescriptorCache<ReadableStream>::descr;
    if (!typeInited) {
        GC_word desc[GC_BITMAP_SIZE(ReadableStream)] = { 0 };
        ReadableStream::fillGCDescriptor(desc);
        descr = GC_make_descriptor(desc, GC_WORD_LEN(ReadableStream));
        typeInited = true;
    }
    return GC_MALLOC_EXPLICITLY_TYPED(size, descr);
}

ScriptBindingInstance* ReadableStream::scriptBindingInstance()
{
    return executionContext()->scriptBindingInstance();
}

ExecutionContext* ReadableStream::executionContext()
{
    return m_reader->executionContext();
}

ReadableStreamDefaultReader* ReadableStream::getReader()
{
    if (locked()) {
        throw new DOMException(executionContext(),
                               DOMException::Code::SCRIPT_TYPE_ERR);
    }

    lock();
    return m_reader;
}

bool ReadableStream::locked()
{
    return m_reader->locked();
}

void ReadableStream::lock()
{
    m_reader->setLocked(true);
}

void ReadableStream::releaseLock()
{
    m_reader->releaseLock();
}

bool ReadableStream::isDisturbedOrLocked()
{
    return m_disturbed || m_reader->locked();
}

Promise* ReadableStream::cancel(ScriptValue reason)
{
    if (locked()) {
        auto* promise = new Promise(scriptBindingInstance());
        promise->reject(createScriptValue(scriptTypeError(
            scriptBindingInstance(), String::fromUTF8("Stream is locked"))));
        return promise;
    }
    return m_reader->cancel(reason);
}

void ReadableStream::close()
{
    if (m_state != Readable) {
        return;
    }
    if (m_source && m_source.value()->first < m_source.value()->chunks.size()) {
        m_source.value()->closeRequested = true;
        // A queued chunk remains readable until consumed.
        for (auto* item : m_pendingBodyPromises) {
            resolveData(item->promise, item->executionContext, item->type);
        }
        m_pendingBodyPromises.clear();
        return;
    }
    m_state = ReadableStream::State::Closed;

    m_reader->closed()->fulfill(scriptUndefined());
    m_reader->runCloseStepsReadRequests();

    for (size_t i = 0; i < m_pendingBodyPromises.size(); i++) {
        auto item = m_pendingBodyPromises[i];
        resolveData(item->promise, item->executionContext, item->type);
    }
    m_pendingBodyPromises.clear();
}

class BodyReadRequest final : public ReadRequest {
public:
    BodyReadRequest(ReadableStream* stream, Promise* promise,
                    ExecutionContext* context, BodyType type)
        : m_stream(stream)
        , m_promise(promise)
        , m_context(context)
        , m_type(type)
    {
    }
    void chunkSteps(ScriptBindingInstance* instance, ScriptValue chunk) override
    {
        m_stream->appendBodyChunk(chunk);
        enqueueMicrotask(
            instance,
            [](void* data) {
                auto* request = static_cast<BodyReadRequest*>(data);
                request->m_stream->reader()->readDefaultReadRequest(request);
            },
            this);
    }
    void closeSteps(ScriptBindingInstance*, ScriptValue) override
    {
        m_stream->resolveData(m_promise, m_context, m_type);
    }
    void errorSteps(ScriptBindingInstance*, ScriptValue reason) override
    {
        m_promise->reject(reason);
    }

private:
    ReadableStream* m_stream;
    Promise* m_promise;
    ExecutionContext* m_context;
    BodyType m_type;
};

void ReadableStream::addPendingBodyPromise(Promise* promise,
                                           ExecutionContext* context,
                                           BodyType type)
{
    if (m_source) {
        m_reader->readDefaultReadRequest(
            new BodyReadRequest(this, promise, context, type));
    } else {
        m_pendingBodyPromises.push_back(
            new PendingBodyPromise(promise, context, type));
    }
}

void ReadableStream::appendBodyChunk(ScriptValue chunk)
{
    if (chunk->isObject()) {
        auto obj = chunk->asObject();
        if (obj->isArrayBufferView()) {
            auto view = obj->asArrayBufferView();
            streamBuffer()->push((const char*)view->rawBuffer(),
                                 view->byteLength());
        } else if (obj->isArrayBufferObject()) {
            auto ab = obj->asArrayBufferObject();
            streamBuffer()->push((const char*)ab->rawBuffer(),
                                 ab->byteLength());
        }
    } else if (chunk->isString()) {
        String* browserString = toBrowserString(scriptBindingInstance(), chunk);
        auto str = browserString->toUTF8NonGCString();
        streamBuffer()->push(str.data(), str.length());
    }
}

bool ReadableStream::bodyComplete() const
{
    return m_state == Closed || (m_source && m_source.value()->closeRequested);
}

void ReadableStream::resolveData(Promise* promise,
                                 ExecutionContext* executionContext,
                                 BodyType type)
{
    if (m_source) {
        auto* source = m_source.value();
        for (size_t i = source->first; i < source->chunks.size(); ++i) {
            appendBodyChunk(source->chunks[i]);
        }
        source->resetQueue();
    }
    if (m_streamBuffer->size() > 0) {
        m_streamBuffer->resolveWithType(promise, executionContext, type);
        m_streamBuffer->clear();
    } else {
        if (type == BodyType::ArrayBuffer) {
            auto scriptArrayBuffer = createScriptArrayBuffer(
                executionContext->scriptBindingInstance(), calloc(1, 1), 0);
            promise->fulfill(createScriptValue(scriptArrayBuffer));
        } else {
            promise->fulfill(createScriptValue(String::emptyString));
        }
    }
}
} // namespace Starfish
