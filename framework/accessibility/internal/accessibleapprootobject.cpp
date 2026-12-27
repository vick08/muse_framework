/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */
#include "accessibleapprootobject.h"

#include <QAccessible>
#include <QGuiApplication>

#include "accessibleapprootinterface.h"

#include "log.h"

using namespace muse::accessibility;

class AccessibilityActivationObserver : public QAccessible::ActivationObserver
{
public:
    AccessibilityActivationObserver()
        : m_active(QAccessible::isActive()) {}

    bool isActive() const { return m_active; }

    void accessibilityActiveChanged(bool active) override { m_active = active; }

private:
    bool m_active = false;
};

static AccessibilityActivationObserver* s_activationObserver = nullptr;

AccessibleAppRootObject::AccessibleAppRootObject()
    : QObject(nullptr)
{
    s_activationObserver = new AccessibilityActivationObserver();
    QAccessible::installActivationObserver(s_activationObserver);
}

void AccessibleAppRootObject::init()
{
    if (m_inited) {
        return;
    }
    m_inited = true;

    QAccessible::installRootObjectHandler(nullptr);
    QAccessible::setRootObject(this);
}

AccessibleAppRootObject::~AccessibleAppRootObject()
{
    if (s_activationObserver) {
        QAccessible::removeActivationObserver(s_activationObserver);
        delete s_activationObserver;
        s_activationObserver = nullptr;
    }
}

QObject* AccessibleAppRootObject::asQObject()
{
    return this;
}

QAccessibleInterface* AccessibleAppRootObject::accessibleInterface(QObject* object)
{
    AccessibleAppRootObject* root = qobject_cast<AccessibleAppRootObject*>(object);
    if (!root) {
        return nullptr;
    }
    return new AccessibleAppRootInterface(root);
}

void AccessibleAppRootObject::registerWindow(QWindow* window, AccessibleObject* windowRoot)
{
    if (!window || !windowRoot) {
        return;
    }

    for (const WindowEntry& entry : m_windows) {
        if (entry.window == window) {
            LOGW() << "Window already registered";
            return;
        }
    }

    m_windows.append({ window, windowRoot });
}

void AccessibleAppRootObject::unregisterWindow(QWindow* window)
{
    for (int i = 0; i < m_windows.size(); ++i) {
        if (m_windows[i].window == window) {
            QAccessibleInterface* iface = QAccessible::queryAccessibleInterface(window);
            if (iface) {
                QAccessible::deleteAccessibleInterface(QAccessible::uniqueId(iface));
            }
            m_windows.removeAt(i);
            return;
        }
    }
}

void AccessibleAppRootObject::registerEmbeddedWindow(QWindow* window, AccessibleObject* rootObject, QObject* parentContainer)
{
    if (!window || !rootObject) {
        return;
    }

    for (int i = m_embeddedWindows.size() - 1; i >= 0; --i) {
        if (!m_embeddedWindows[i].window || !m_embeddedWindows[i].rootObject) {
            m_embeddedWindows.removeAt(i);
        }
    }

    for (EmbeddedWindowEntry& entry : m_embeddedWindows) {
        if (entry.window == window) {
            entry.rootObject = rootObject;
            entry.parentContainer = parentContainer;
            return;
        }
    }

    m_embeddedWindows.append({ window, rootObject, parentContainer });
}

void AccessibleAppRootObject::unregisterEmbeddedWindow(QWindow* window)
{
    bool foundAlive = false;
    for (int i = m_embeddedWindows.size() - 1; i >= 0; --i) {
        const bool isDead = !m_embeddedWindows[i].window;
        const bool isMatch = window && m_embeddedWindows[i].window == window;
        if (isMatch) {
            foundAlive = true;
        }
        if (isDead || isMatch) {
            m_embeddedWindows.removeAt(i);
        }
    }

    if (foundAlive && window) {
        QAccessibleInterface* iface = QAccessible::queryAccessibleInterface(window);
        if (iface) {
            QAccessible::deleteAccessibleInterface(QAccessible::uniqueId(iface));
        }
    }
}

AccessibleObject* AccessibleAppRootObject::embeddedWindowRoot(QWindow* window) const
{
    if (!window) {
        return nullptr;
    }

    for (const EmbeddedWindowEntry& entry : m_embeddedWindows) {
        if (entry.window == window && entry.rootObject) {
            return entry.rootObject.data();
        }
    }

    return nullptr;
}

QObject* AccessibleAppRootObject::embeddedWindowParent(QWindow* window) const
{
    if (!window) {
        return nullptr;
    }

    for (const EmbeddedWindowEntry& entry : m_embeddedWindows) {
        if (entry.window == window && entry.rootObject) {
            return entry.parentContainer.data();
        }
    }

    return nullptr;
}

int AccessibleAppRootObject::windowCount() const
{
    return m_windows.size();
}

QWindow* AccessibleAppRootObject::windowAt(int index) const
{
    if (index < 0 || index >= m_windows.size()) {
        return nullptr;
    }
    return m_windows[index].window;
}

AccessibleObject* AccessibleAppRootObject::windowRoot(QWindow* window) const
{
    for (const WindowEntry& entry : m_windows) {
        if (entry.window == window) {
            return entry.windowRoot;
        }
    }
    return nullptr;
}

QAccessibleInterface* AccessibleAppRootObject::windowIface(int index) const
{
    QWindow* w = windowAt(index);
    if (!w) {
        return nullptr;
    }
    return QAccessible::queryAccessibleInterface(w);
}

bool AccessibleAppRootObject::isAccessibilityActive() const
{
    return s_activationObserver && s_activationObserver->isActive();
}
