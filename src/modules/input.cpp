// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "input.h"

#include "app/app.h"
#include "core/bus.h"
#include "core/kdeconfig.h"

#include <QFile>
#include <QKeySequence>
#include <QXmlStreamReader>
#include <algorithm>
#include <libintl.h>

using namespace Qt::StringLiterals;

static const QString kKWin = u"org.kde.KWin"_s;
static const QString kInput = u"/org/kde/KWin/InputDevice"_s;

Input::Input(QObject *parent)
    : QObject(parent)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    for (const QString &signal : {u"deviceAdded"_s, u"deviceRemoved"_s})
        bus.connect(kKWin, kInput, u"org.kde.KWin.InputDeviceManager"_s, signal, this, SLOT(readDevices()));
    readDevices();
    readKeyboard();
}

void Input::readDevices()
{
    Bus::get(Bus::session(kKWin, kInput, u"org.kde.KWin.InputDeviceManager"_s), u"devicesSysNames"_s, this, [this](const QVariant &v) {
        const QStringList names = v.toStringList();
        m_pending = int(names.size());
        auto found = std::make_shared<QVariantList>();
        const auto done = [this, found] {
            std::sort(found->begin(), found->end(), [](const QVariant &a, const QVariant &b) {
                return a.toMap().value(u"sysName"_s).toString() < b.toMap().value(u"sysName"_s).toString();
            });
            m_devices = *found;
            m_devicesLoaded = true;
            emit devicesChanged();
        };
        if (names.isEmpty())
            done();
        for (const QString &name : names) {
            Bus::getAll(Bus::session(kKWin, kInput + u'/' + name, u"org.kde.KWin.InputDevice"_s), this, [this, name, found, done](const QVariantMap &p, bool ok) {
                const bool touchpad = p.value(u"touchpad"_s).toBool();
                if (ok && p.value(u"pointer"_s).toBool() && (touchpad || p.value(u"supportsPointerAcceleration"_s).toBool()
                                                              || p.value(u"supportsNaturalScroll"_s).toBool())) {
                    found->append(QVariantMap{{u"sysName"_s, name}, {u"name"_s, p.value(u"name"_s)}, {u"touchpad"_s, touchpad},
                        {u"speed"_s, p.value(u"pointerAcceleration"_s)}, {u"canSpeed"_s, p.value(u"supportsPointerAcceleration"_s)},
                        {u"natural"_s, p.value(u"naturalScroll"_s)}, {u"canNatural"_s, p.value(u"supportsNaturalScroll"_s)},
                        {u"left"_s, p.value(u"leftHanded"_s)}, {u"canLeft"_s, p.value(u"supportsLeftHanded"_s)},
                        {u"tap"_s, p.value(u"tapToClick"_s)}, {u"canTap"_s, p.value(u"tapFingerCount"_s).toInt() > 0},
                        {u"typing"_s, p.value(u"disableWhileTyping"_s)}, {u"canTyping"_s, p.value(u"supportsDisableWhileTyping"_s)},
                        {u"flat"_s, p.value(u"pointerAccelerationProfileFlat"_s)}, {u"canFlat"_s, p.value(u"supportsPointerAccelerationProfileFlat"_s)}});
                }
                if (--m_pending == 0)
                    done();
            });
        }
    });
}

void Input::setDevice(const QString &sysName, const QString &property, const QVariant &value)
{
    static const QStringList allowed = {u"pointerAcceleration"_s, u"naturalScroll"_s, u"leftHanded"_s, u"tapToClick"_s,
                                        u"disableWhileTyping"_s, u"pointerAccelerationProfileFlat"_s};
    const bool known = std::any_of(m_devices.cbegin(), m_devices.cend(), [&](const QVariant &v) { return v.toMap().value(u"sysName"_s) == sysName; });
    if (!known || !allowed.contains(property))
        return;
    const Bus::Target device = Bus::session(kKWin, kInput + u'/' + sysName, u"org.kde.KWin.InputDevice"_s);
    // O KWin aplica na hora e guarda no kcminputrc. O tipo precisa ser exato.
    const bool speed = property == "pointerAcceleration"_L1;
    // Desligar o perfil "flat" exige ligar o outro
    const bool adaptive = property == "pointerAccelerationProfileFlat"_L1 && !value.toBool();
    Bus::set(device, adaptive ? u"pointerAccelerationProfileAdaptive"_s : property,
             speed ? QVariant(qBound(-1.0, value.toDouble(), 1.0)) : adaptive ? QVariant(true) : QVariant(value.toBool()), this,
             [this](const Bus::Reply &r) { App::check(r.error); readDevices(); });
}

QList<QPair<QString, QString>> Input::parseLayouts(const QString &rules)
{
    QList<QPair<QString, QString>> out;
    QFile f(rules);
    if (!f.open(QIODevice::ReadOnly))
        return out;
    QXmlStreamReader xml(&f);
    QString layout, variant;
    bool inList = false, inVariant = false;
    while (!xml.atEnd()) {
        const auto token = xml.readNext();
        if (token == QXmlStreamReader::StartElement) {
            const QStringView n = xml.name();
            if (n == "layoutList"_L1) inList = true;
            else if (!inList) continue;
            else if (n == "layout"_L1) layout.clear();
            else if (n == "variant"_L1) { inVariant = true; variant.clear(); }
            else if (n == "name"_L1) (inVariant ? variant : layout) = xml.readElementText();
            else if (n == "description"_L1) out.append({layout + u'|' + (inVariant ? variant : QString()), xml.readElementText()});
        } else if (token == QXmlStreamReader::EndElement) {
            if (xml.name() == "variant"_L1) inVariant = false;
            else if (xml.name() == "layoutList"_L1) break;
        }
    }
    return out;
}

QVariantList Input::allLayouts()
{
    if (!m_all.isEmpty())
        return m_all;
    // Nomes no idioma do sistema, pelas traduções do próprio xkeyboard-config
    ::bind_textdomain_codeset("xkeyboard-config", "UTF-8");
    for (const auto &[value, english] : parseLayouts(u"/usr/share/X11/xkb/rules/evdev.xml"_s)) {
        const QString text = QString::fromUtf8(::dgettext("xkeyboard-config", english.toUtf8().constData()));
        m_names.insert(value, text);
        m_all.append(QVariantMap{{u"value"_s, value}, {u"text"_s, text}});
    }
    std::sort(m_all.begin(), m_all.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(u"text"_s).toString().localeAwareCompare(b.toMap().value(u"text"_s).toString()) < 0;
    });
    return m_all;
}

QString Input::layoutText(const QString &layout, const QString &variant)
{
    allLayouts();
    return m_names.value(layout + u'|' + variant, variant.isEmpty() ? layout : layout + u" ("_s + variant + u')');
}

void Input::readKeyboard()
{
    KdeConfig::refresh(u"kxkbrc"_s);
    KdeConfig::refresh(u"kcminputrc"_s);
    const KConfigGroup layout = KdeConfig::group(u"kxkbrc"_s, {u"Layout"_s});
    m_layouts.clear();
    if (layout.readEntry("Use", false)) {
        const QStringList layouts = layout.readEntry("LayoutList", QStringList());
        const QStringList variants = layout.readEntry("VariantList", QStringList());
        for (qsizetype i = 0; i < layouts.size(); ++i)
            m_layouts.append(QVariantMap{{u"layout"_s, layouts.at(i)}, {u"variant"_s, variants.value(i)}, {u"text"_s, layoutText(layouts.at(i), variants.value(i))}});
    }
    const KConfigGroup keyboard = KdeConfig::group(u"kcminputrc"_s, {u"Keyboard"_s});
    m_repeatDelay = keyboard.readEntry("RepeatDelay", 600);
    m_repeatRate = qRound(keyboard.readEntry("RepeatRate", 25.0));
    m_numLock = keyboard.readEntry("NumLock", 2);
    emit keyboardChanged();
}

void Input::saveLayouts(const QStringList &layouts, const QStringList &variants)
{
    const QStringList g{u"Layout"_s};
    QStringList names = KdeConfig::group(u"kxkbrc"_s, g).readEntry("DisplayNames", QStringList());
    bool ok = KdeConfig::write(u"kxkbrc"_s, g, "LayoutList", layouts) && KdeConfig::write(u"kxkbrc"_s, g, "VariantList", variants)
        && KdeConfig::write(u"kxkbrc"_s, g, "Use", !layouts.isEmpty());
    // Os rótulos são por posição: com a lista mudada, deixariam de corresponder
    if (!names.isEmpty())
        ok = KdeConfig::remove(u"kxkbrc"_s, g, "DisplayNames") && ok;
    App::check(ok);
    Bus::emitSignal(u"/Layouts"_s, u"org.kde.keyboard"_s, u"reloadConfig"_s);
    readKeyboard();
}

static void split(const QVariantList &from, QStringList &layouts, QStringList &variants)
{
    for (const QVariant &v : from) {
        layouts.append(v.toMap().value(u"layout"_s).toString());
        variants.append(v.toMap().value(u"variant"_s).toString());
    }
}

void Input::addLayout(const QString &value)
{
    allLayouts();
    if (!m_names.contains(value))
        return;
    QStringList layouts, variants;
    split(m_layouts, layouts, variants);
    const QString layout = value.section(u'|', 0, 0), variant = value.section(u'|', 1);
    for (qsizetype i = 0; i < layouts.size(); ++i)
        if (layouts.at(i) == layout && variants.at(i) == variant)
            return;
    if (layouts.size() >= 4) {      // limite do próprio XKB
        App::notify(tr("O sistema aceita no máximo quatro layouts."));
        return;
    }
    layouts.append(layout);
    variants.append(variant);
    saveLayouts(layouts, variants);
}

void Input::removeLayout(int index)
{
    QStringList layouts, variants;
    split(m_layouts, layouts, variants);
    if (index < 0 || index >= layouts.size() || layouts.size() < 2)
        return;
    layouts.removeAt(index);
    variants.removeAt(index);
    saveLayouts(layouts, variants);
}

void Input::preferLayout(int index)
{
    QStringList layouts, variants;
    split(m_layouts, layouts, variants);
    if (index <= 0 || index >= layouts.size())
        return;
    layouts.move(index, 0);
    variants.move(index, 0);
    saveLayouts(layouts, variants);
}

void Input::setRepeat(int delay, int rate)
{
    App::check(KdeConfig::write(u"kcminputrc"_s, {u"Keyboard"_s}, "RepeatDelay", qBound(100, delay, 2000))
               && KdeConfig::write(u"kcminputrc"_s, {u"Keyboard"_s}, "RepeatRate", double(qBound(1, rate, 100))));
    readKeyboard();
}

void Input::setNumLock(int mode)
{
    App::check(KdeConfig::write(u"kcminputrc"_s, {u"Keyboard"_s}, "NumLock", qBound(0, mode, 2)));
    readKeyboard();
}

QVariantList Input::shortcuts() const
{
    struct Action { QString group, key, label; };
    const QList<Action> actions = {
        {u"plasmashell"_s, u"activate application launcher"_s, tr("Abrir o menu de aplicativos")},
        {u"kwin"_s, u"Overview"_s, tr("Ver todas as janelas")},
        {u"kwin"_s, u"Walk Through Windows"_s, tr("Alternar entre janelas")},
        {u"kwin"_s, u"Window Close"_s, tr("Fechar a janela")},
        {u"kwin"_s, u"Window Maximize"_s, tr("Maximizar a janela")},
        {u"kwin"_s, u"Show Desktop"_s, tr("Mostrar a área de trabalho")},
        {u"ksmserver"_s, u"Lock Session"_s, tr("Bloquear a tela")},
        {u"KDE Keyboard Layout Switcher"_s, u"Switch to Next Keyboard Layout"_s, tr("Trocar o layout do teclado")},
    };
    KdeConfig::refresh(u"kglobalshortcutsrc"_s);
    QVariantList out;
    for (const Action &a : actions) {
        // "atual,padrão,descrição"; vários atalhos separados por tabulação
        const QStringList entry = KdeConfig::group(u"kglobalshortcutsrc"_s, {a.group}).readEntry(a.key, QStringList());
        if (entry.isEmpty())
            continue;
        QStringList keys;
        for (const QString &k : entry.first().split(u'\t', Qt::SkipEmptyParts))
            if (k != "none"_L1)
                keys.append(QKeySequence::fromString(k, QKeySequence::PortableText).toString(QKeySequence::NativeText));
        out.append(QVariantMap{{u"label"_s, a.label}, {u"value"_s, keys.isEmpty() ? tr("Nenhum") : keys.join(u"  ou  "_s)}});
    }
    return out;
}
