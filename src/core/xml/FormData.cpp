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

#include <EscargotPublic.h>
using namespace Escargot;

#include "StarfishConfig.h"
#include "core/xml/FormData.h"
#include "core/fileapi/File.h"
#include "core/util/RandomEngine.h"
#include "core/util/TextConverter.h"
#include "platform/loader/ResourceURL.h"
#include "core/dom/ExecutionContext.h"
#include "core/dom/HTMLFormElement.h"
#include "core/dom/DOMException.h"
#include "core/modules/profiling/Profiling.h"

namespace Starfish {

FormDataSetItem::FormDataSetItem(String* name, String* value, String* type)
    : m_name(scalarValueString(name))
    , m_value(scalarValueString(value))
    , m_type(type)
{
}

void* FormDataSetItem::operator new(size_t size)
{
    STARFISH_ASSERT(size == sizeof(FormDataSetItem));
    bool& typeInited = GCDescriptorCache<FormDataSetItem>::inited;
    GC_descr& descr = GCDescriptorCache<FormDataSetItem>::descr;
    if (!typeInited) {
        GC_word desc[GC_BITMAP_SIZE(FormDataSetItem)] = { 0 };
        GC_set_bit(desc, GC_WORD_OFFSET(FormDataSetItem, m_file));
        GC_set_bit(desc, GC_WORD_OFFSET(FormDataSetItem, m_name));
        GC_set_bit(desc, GC_WORD_OFFSET(FormDataSetItem, m_value));
        GC_set_bit(desc, GC_WORD_OFFSET(FormDataSetItem, m_type));
        descr = GC_make_descriptor(desc, GC_WORD_LEN(FormDataSetItem));
        typeInited = true;
    }
    return GC_MALLOC_EXPLICITLY_TYPED(size, descr);
}

FormSubmitData::FormSubmitData(GCVector<FormDataSetItem*>* formDataSet,
                               EncodeType enctype, String* method)
    : m_formDataSet(formDataSet)
    , m_enctype(enctype)
    , m_method(method)
{
}

void* FormSubmitData::operator new(size_t size)
{
    STARFISH_ASSERT(size == sizeof(FormSubmitData));
    bool& typeInited = GCDescriptorCache<FormSubmitData>::inited;
    GC_descr& descr = GCDescriptorCache<FormSubmitData>::descr;
    if (!typeInited) {
        GC_word desc[GC_BITMAP_SIZE(FormSubmitData)] = { 0 };
        GC_set_bit(desc, GC_WORD_OFFSET(FormSubmitData, m_formDataSet));
        GC_set_bit(desc, GC_WORD_OFFSET(FormSubmitData, m_method));
        descr = GC_make_descriptor(desc, GC_WORD_LEN(FormSubmitData));
        typeInited = true;
    }
    return GC_MALLOC_EXPLICITLY_TYPED(size, descr);
}

// HTML converts isolated CR and LF to CRLF when serializing form entries.
// FormData's DOM getters still expose the original strings.
static String* normalizeFormLineBreaks(String* value)
{
    auto chars = value->bufferAccessData();
    StringBuilder result;
    size_t start = 0;
    for (size_t i = 0; i < chars.length; ++i) {
        char32_t c = chars.charAt(i);
        if (c == '\r' && i + 1 < chars.length && chars.charAt(i + 1) == '\n') {
            ++i;
        } else if (c == '\r' || c == '\n') {
            result.appendString(value->substring(start, i - start));
            result.appendString("\r\n");
            start = i + 1;
        }
    }
    if (start == 0) {
        return value;
    }
    result.appendString(value->substring(start, chars.length - start));
    return result.finalize();
}

static String* submissionValue(FormDataSetItem* entry)
{
    if (entry->m_type->equals("hidden") &&
        entry->m_name->equalsIgnoreCase("_charset_")) {
        return String::fromUTF8("UTF-8");
    }
    return entry->m_value;
}

String* FormSubmitData::encodeURLEncoded(
    const GCVector<FormDataSetItem*>& entries)
{
    StringBuilder result;
    for (size_t i = 0; i < entries.size(); ++i) {
        if (i) {
            result.appendChar('&');
        }
        auto* entry = entries[i];
        result.appendString(ResourceURL::createPercentEncodingString(
            normalizeFormLineBreaks(entry->m_name), true));
        result.appendChar('=');
        result.appendString(ResourceURL::createPercentEncodingString(
            normalizeFormLineBreaks(submissionValue(entry)), true));
    }
    return result.finalize();
}

static void appendDispositionParameter(std::string& body, String* value)
{
    for (char c : value->toUTF8NonGCString()) {
        switch (c) {
        case '\r':
            body += "%0D";
            break;
        case '\n':
            body += "%0A";
            break;
        case '"':
            body += "%22";
            break;
        default:
            body += c;
        }
    }
}

String* FormSubmitData::encodeMultipart(
    const GCVector<FormDataSetItem*>& entries, std::string& body)
{
    // HTML's multipart/form-data encoding algorithm requires a fresh boundary
    // with at least 95 bits of entropy. Each of the 32 hex digits carries four.
    static const char digits[] = "0123456789abcdef";
    std::string boundary = "----Starfish";
    auto& random = RandomEngine::instance().device();
    for (size_t i = 0; i < 4; ++i) {
        uint32_t bits = random();
        for (size_t j = 0; j < 8; ++j, bits >>= 4) {
            boundary += digits[bits & 15];
        }
    }
    for (auto* entry : entries) {
        body += "--" + boundary + "\r\nContent-Disposition: form-data; name=\"";
        appendDispositionParameter(body,
                                   normalizeFormLineBreaks(entry->m_name));
        if (entry->m_type->equals("file")) {
            body += "\"; filename=\"";
            appendDispositionParameter(body, entry->m_value);
            body += "\"\r\nContent-Type: ";
            auto file = entry->m_file;
            if (file && !file.value()->type()->isEmpty()) {
                body += file.value()->type()->toUTF8NonGCString();
            } else {
                body += "application/octet-stream";
            }
            body += "\r\n\r\n";
            if (file && file.value()->size()) {
                body.append(static_cast<const char*>(file.value()->data()),
                            file.value()->size());
            }
        } else {
            body += "\"\r\n\r\n";
            body += normalizeFormLineBreaks(submissionValue(entry))
                        ->toUTF8NonGCString();
        }
        body += "\r\n";
    }
    body += "--" + boundary + "--\r\n";
    return String::fromUTF8("multipart/form-data; boundary=")
        ->concat(String::fromUTF8(boundary.data(), boundary.size()));
}

FileOrUSVString FormDataSetItem::entryValue() const
{
    return m_file ? FileOrUSVString::createFile(m_file.value())
                  : FileOrUSVString::createUSVString(m_value);
}

FormData::FormData(ExecutionContext* executionContext,
                   Optional<HTMLFormElement*> form,
                   Optional<HTMLElement*> submitter)
    : ScriptWrappable(this)
    , m_executionContext(executionContext)
{
    if (!form) {
        m_list = new (GC) GCVector<FormDataSetItem*>();
        return;
    }
    if (submitter) {
        auto* element = submitter.value();
        if (!(element->isHTMLButtonElement() ||
              element->isHTMLInputElement()) ||
            !(element->asHTMLFormControl()->type()->equals("submit") ||
              (element->isHTMLInputElement() &&
               element->asHTMLFormControl()->type()->equals("image")))) {
            throw new DOMException(executionContext,
                                   DOMException::SCRIPT_TYPE_ERR,
                                   "The submitter must be a submit button.");
        }
        if (element->asHTMLFormControl()->form() != form.value()) {
            throw new DOMException(
                executionContext, DOMException::NOT_FOUND_ERR,
                "The submitter does not belong to this form.");
        }
    }
    m_list = form.value()->createFormDataSet(submitter);
}

ScriptBindingInstance* FormData::scriptBindingInstance()
{
    return m_executionContext->scriptBindingInstance();
}

void FormData::append(String* name, String* value)
{
    m_list->push_back(new FormDataSetItem(name, value, String::emptyString));
}

void FormData::set(String* name, String* value)
{
    setEntry(new FormDataSetItem(name, value, String::emptyString));
}

FormDataSetItem* FormData::createFileEntry(String* name, Blob* blob,
                                           Optional<String*> filename)
{
    Optional<File*> source;
    if (blob->isFile()) {
        source = static_cast<File*>(blob);
    }
    File* file = source && !filename
                     ? source.value()
                     : new File(m_executionContext, blob,
                                filename ? scalarValueString(filename.value())
                                         : String::fromUTF8("blob"),
                                source ? source.value()->lastModified()
                                       : static_cast<int64_t>(timestamp()));
    auto* entry =
        new FormDataSetItem(name, file->name(), String::fromUTF8("file"));
    entry->m_file = file;
    return entry;
}

void FormData::append(String* name, Blob* blob, Optional<String*> filename)
{
    m_list->push_back(createFileEntry(name, blob, filename));
}

void FormData::set(String* name, Blob* blob, Optional<String*> filename)
{
    setEntry(createFileEntry(name, blob, filename));
}

void FormData::setEntry(FormDataSetItem* entry)
{
    auto first = findByName(entry->m_name);
    if (first == m_list->end()) {
        m_list->push_back(entry);
        return;
    }
    *first = entry;
    m_list->erase(std::remove_if(first + 1, m_list->end(),
                                 [entry](const FormDataSetItem* other) {
                                     return other->m_name->equals(
                                         entry->m_name);
                                 }),
                  m_list->end());
}

bool FormData::has(String* name)
{
    return (findByName(name) != m_list->end());
}

void FormData::remove(String* name)
{
    name = scalarValueString(name);
    m_list->erase(std::remove_if(m_list->begin(), m_list->end(),
                                 [name](const FormDataSetItem* item) {
                                     return item->m_name->equals(name);
                                 }),
                  m_list->end());
}

Optional<FileOrUSVString> FormData::get(String* name)
{
    auto it = findByName(name);

    if (it != m_list->end()) {
        return (*it)->entryValue();
    }
    return NullOption;
}

GCVector<FileOrUSVString> FormData::getAll(String* name) const
{
    name = scalarValueString(name);
    GCVector<FileOrUSVString> ret;

    std::for_each(m_list->begin(), m_list->end(),
                  [&](const FormDataSetItem* item) {
                      if (item->m_name->equals(name)) {
                          ret.push_back(item->entryValue());
                      }
                  });

    return ret;
}

GCVector<FormDataSetItem*>::iterator FormData::findByName(String* name)
{
    name = scalarValueString(name);
    auto f = [name](const FormDataSetItem* item) {
        return item->m_name->equals(name);
    };
    return std::find_if(m_list->begin(), m_list->end(), f);
}

class FormDataIterationSource final
    : public IterationSource<Optional<String*>, Optional<FileOrUSVString>> {
public:
    explicit FormDataIterationSource(GCVector<FormDataSetItem*>* entries)
        : m_entries(entries)
    {
    }

    bool next(ExecutionStateRef*, Optional<String*>& key,
              Optional<FileOrUSVString>& value) override
    {
        if (m_index >= m_entries->size()) {
            return false;
        }
        auto* entry = (*m_entries)[m_index++];
        key = entry->m_name;
        value = entry->entryValue();
        return true;
    }

private:
    GCVector<FormDataSetItem*>* m_entries;
    size_t m_index{ 0 };
};

IterationSource<Optional<String*>, Optional<FileOrUSVString>>*
FormData::startIteration(ExecutionStateRef*)
{
    return new FormDataIterationSource(m_list);
}

} // namespace Starfish
