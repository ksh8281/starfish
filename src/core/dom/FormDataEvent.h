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

#ifndef __StarfishFormDataEvent__
#define __StarfishFormDataEvent__

#include "core/dom/Event.h"
#include "core/xml/FormData.h"

namespace Starfish {
struct FormDataEventInit : EventInit {
    STARFISH_MAKE_STACK_ALLOCATED()
public:
    // Web IDL requires the member before a converted dictionary can be used.
    FormData* formData() const
    {
        return m_formData.value();
    }
    void setFormData(FormData* data)
    {
        m_formData = data;
    }

private:
    Optional<FormData*> m_formData;
};

class FormDataEvent : public Event {
public:
    FormDataEvent(ExecutionContext* context, String* type,
                  const FormDataEventInit& init)
        : Event(context, type, init)
        , m_formData(init.formData())
    {
    }

    void init(ScriptBindingInstance* instance, void* domObjectPointer) override;
    bool isFormDataEvent() const override;

    FormData* formData() const
    {
        return m_formData;
    }

private:
    FormData* m_formData;
};
} // namespace Starfish

#endif
