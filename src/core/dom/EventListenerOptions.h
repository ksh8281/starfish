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

#ifndef __StarfishEventListenerOptions__
#define __StarfishEventListenerOptions__

#include "StarfishBase.h"
#include "core/dom/AbortSignal.h"

namespace Starfish {

struct EventListenerOptions {
    DEFINE_GETTER_SETTER(bool, capture, Capture);

private:
    bool m_capture = false;
};

struct AddEventListenerOptions : EventListenerOptions {
    DEFINE_GETTER_SETTER(bool, once, Once);

    bool passive() const
    {
        return m_passive.valueOr(false);
    }
    bool hasPassive() const
    {
        return m_passive.hasValue();
    }
    void setPassive(bool passive)
    {
        m_passive = passive;
    }
    AbortSignal* signal() const
    {
        return m_signal.value();
    }
    bool hasSignal() const
    {
        return m_signal.hasValue();
    }
    void setSignal(AbortSignal* signal)
    {
        m_signal = signal;
    }

private:
    bool m_once = false;
    Optional<bool> m_passive;
    Optional<AbortSignal*> m_signal;
};

} // namespace Starfish
#endif
