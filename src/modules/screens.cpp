// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "screens.h"

#include "app/app.h"

#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QProcess>
#include <QScreen>
#include <QStandardPaths>
#include <algorithm>

using namespace Qt::StringLiterals;

static const QString kTool = u"kscreen-doctor"_s;

const Screens::Mode *Screens::Output::mode() const
{
    for (const Mode &m : modes)
        if (m.id == modeId)
            return &m;
    return nullptr;
}

QSize Screens::Output::logicalSize() const
{
    const Mode *m = mode();
    if (!m || scale <= 0)
        return {};
    const QSize size = rotation == 2 || rotation == 8 ? m->size.transposed() : m->size;
    return {qRound(size.width() / scale), qRound(size.height() / scale)};
}

Screens::Screens(QObject *parent)
    : QObject(parent)
{
    m_ticker.setInterval(1000);
    connect(&m_ticker, &QTimer::timeout, this, [this] {
        --m_countdown;
        if (m_countdown <= 0)
            revert();
        else
            emit countdownChanged();
    });
    m_reread.setSingleShot(true);
    m_reread.setInterval(700);
    connect(&m_reread, &QTimer::timeout, this, &Screens::read);
    const auto later = [this] { m_reread.start(); };
    connect(qGuiApp, &QGuiApplication::screenAdded, this, later);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, later);
    read();
}

Screens::~Screens()
{
    // Fechar o PConfig sem confirmar também desfaz
    if (m_countdown <= 0 || m_previous.isEmpty())
        return;
    QProcess p;
    p.setProgram(kTool);
    p.setArguments(arguments(m_previous));
    p.setStandardOutputFile(QProcess::nullDevice());
    p.setStandardErrorFile(QProcess::nullDevice());
    p.startDetached();
}

bool Screens::available() const { return !QStandardPaths::findExecutable(kTool).isEmpty(); }

QList<Screens::Output> Screens::parse(const QByteArray &json)
{
    QList<Output> out;
    // Avisos podem sair antes do JSON
    const QJsonObject root = QJsonDocument::fromJson(json.mid(qMax(qsizetype(0), json.indexOf('{')))).object();
    for (const QJsonValue &v : root.value("outputs"_L1).toArray()) {
        const QJsonObject o = v.toObject();
        if (!o.value("connected"_L1).toBool())
            continue;
        Output output;
        output.id = o.value("id"_L1).toInt();
        output.name = o.value("name"_L1).toString();
        output.modeId = o.value("currentModeId"_L1).toString();
        output.enabled = o.value("enabled"_L1).toBool();
        output.priority = o.value("priority"_L1).toInt();
        output.rotation = o.value("rotation"_L1).toInt(1);
        output.scale = o.value("scale"_L1).toDouble(1);
        output.pos = {o.value("pos"_L1).toObject().value("x"_L1).toInt(), o.value("pos"_L1).toObject().value("y"_L1).toInt()};
        for (const QJsonValue &m : o.value("modes"_L1).toArray()) {
            const QJsonObject mode = m.toObject(), size = mode.value("size"_L1).toObject();
            output.modes.append({mode.value("id"_L1).toString(), {size.value("width"_L1).toInt(), size.value("height"_L1).toInt()},
                                 mode.value("refreshRate"_L1).toDouble()});
        }
        out.append(output);
    }
    std::sort(out.begin(), out.end(), [](const Output &a, const Output &b) {
        const auto rank = [](const Output &o) { return o.enabled && o.priority > 0 ? o.priority : 1000 + o.id; };
        return rank(a) < rank(b);
    });
    return out;
}

QStringList Screens::arguments(const QList<Output> &outputs)
{
    QStringList args;
    for (const Output &o : outputs) {
        const QString prefix = u"output.%1."_s.arg(o.id);
        args.append(prefix + (o.enabled ? u"enable"_s : u"disable"_s));
        if (!o.enabled)
            continue;
        static const QHash<int, QString> rotations = {{1, u"none"_s}, {2, u"left"_s}, {4, u"inverted"_s}, {8, u"right"_s}};
        if (!o.modeId.isEmpty())
            args.append(prefix + u"mode."_s + o.modeId);
        args.append(prefix + u"scale."_s + QString::number(o.scale, 'g', 6));
        args.append(prefix + u"rotation."_s + rotations.value(o.rotation, u"none"_s));
        args.append(prefix + u"position.%1,%2"_s.arg(o.pos.x()).arg(o.pos.y()));
        if (o.priority > 0)
            args.append(prefix + u"priority.%1"_s.arg(o.priority));
    }
    return args;
}

QString Screens::sideOf(const Output &o, const Output &p)
{
    const QSize os = o.logicalSize(), ps = p.logicalSize();
    if (o.pos.x() + os.width() <= p.pos.x()) return u"left"_s;
    if (o.pos.x() >= p.pos.x() + ps.width()) return u"right"_s;
    if (o.pos.y() + os.height() <= p.pos.y()) return u"above"_s;
    if (o.pos.y() >= p.pos.y() + ps.height()) return u"below"_s;
    return u"same"_s;           // espelhada ou sobreposta
}

void Screens::place(QList<Output> &outputs, const QString &side)
{
    QList<Output *> on;
    for (Output &o : outputs)
        if (o.enabled)
            on.append(&o);
    if (on.size() == 1)
        on.first()->pos = {0, 0};
    if (on.size() != 2 || side == "same"_L1)
        return;
    std::stable_sort(on.begin(), on.end(), [](const Output *a, const Output *b) { return a->priority < b->priority; });
    Output &p = *on.at(0), &s = *on.at(1);
    const QSize ps = p.logicalSize(), ss = s.logicalSize();
    p.pos = {0, 0};
    s.pos = side == "left"_L1 ? QPoint(-ss.width(), 0) : side == "above"_L1 ? QPoint(0, -ss.height())
          : side == "below"_L1 ? QPoint(0, ps.height()) : QPoint(ps.width(), 0);
    const QPoint corner(qMin(0, s.pos.x()), qMin(0, s.pos.y()));
    p.pos -= corner;
    s.pos -= corner;
}

void Screens::read()
{
    if (!available() || m_busy) {
        m_loaded = true;
        emit changed();
        return;
    }
    auto *p = new QProcess(this);
    p->setStandardErrorFile(QProcess::nullDevice());
    connect(p, &QProcess::finished, this, [this, p] {
        m_outputs = parse(p->readAllStandardOutput());
        p->deleteLater();
        m_loaded = true;
        buildView();
    });
    p->start(kTool, {u"--json"_s});
}

void Screens::buildView()
{
    m_view.clear();
    const auto primary = std::find_if(m_outputs.cbegin(), m_outputs.cend(), [](const Output &o) { return o.enabled; });
    for (const Output &o : std::as_const(m_outputs)) {
        const Mode *current = o.mode();
        QList<QSize> sizes;
        for (const Mode &m : o.modes)
            if (!sizes.contains(m.size))
                sizes.append(m.size);
        std::sort(sizes.begin(), sizes.end(), [](QSize a, QSize b) { return a.width() != b.width() ? a.width() > b.width() : a.height() > b.height(); });
        QVariantList resolutions, rates;
        for (const QSize s : std::as_const(sizes))
            resolutions.append(QVariantMap{{u"value"_s, u"%1x%2"_s.arg(s.width()).arg(s.height())}, {u"text"_s, u"%1 × %2"_s.arg(s.width()).arg(s.height())},
                                           {u"size"_s, s}});
        QList<Mode> same;
        for (const Mode &m : o.modes)
            if (current && m.size == current->size)
                same.append(m);
        std::sort(same.begin(), same.end(), [](const Mode &a, const Mode &b) { return a.refresh > b.refresh; });
        for (const Mode &m : std::as_const(same))
            rates.append(QVariantMap{{u"value"_s, m.id}, {u"text"_s, QLocale().toString(m.refresh, 'f', 2) + u" Hz"_s}});
        const bool internal = o.name.startsWith("eDP"_L1) || o.name.startsWith("LVDS"_L1) || o.name.startsWith("DSI"_L1);
        const bool isPrimary = primary != m_outputs.cend() && &o == &*primary;
        m_view.append(QVariantMap{{u"id"_s, o.id}, {u"name"_s, internal ? tr("Tela do notebook") : tr("Monitor %1").arg(o.name)}, {u"enabled"_s, o.enabled},
            {u"primary"_s, isPrimary}, {u"scale"_s, o.scale}, {u"rotation"_s, o.rotation},
            {u"resolution"_s, current ? u"%1x%2"_s.arg(current->size.width()).arg(current->size.height()) : QString()}, {u"modeId"_s, o.modeId},
            {u"resolutions"_s, resolutions}, {u"rates"_s, rates},
            {u"side"_s, isPrimary || !o.enabled || primary == m_outputs.cend() ? QString() : sideOf(o, *primary)}});
    }
    emit changed();
}

void Screens::change(int id, const std::function<void(Output &)> &edit, const QString &wantedSide)
{
    if (m_busy || m_countdown > 0)
        return;
    QList<Output> wanted = m_outputs;
    const auto it = std::find_if(wanted.begin(), wanted.end(), [&](const Output &o) { return o.id == id; });
    if (it == wanted.end())
        return;
    // A posição de duas telas depende do tamanho de ambas: guarda o lado e recalcula depois
    QString side = wantedSide;
    if (side.isEmpty()) {
        side = u"right"_s;
        QList<const Output *> on;
        for (const Output &o : std::as_const(m_outputs))
            if (o.enabled)
                on.append(&o);
        if (on.size() == 2)
            side = sideOf(*on.at(1), *on.at(0));
    }
    edit(*it);
    if (std::none_of(wanted.cbegin(), wanted.cend(), [](const Output &o) { return o.enabled; })) {
        App::notify(tr("Pelo menos uma tela precisa ficar ligada."));
        emit changed();
        return;
    }
    // As prioridades precisam ser 1, 2, 3… entre as telas ligadas
    QList<Output *> on;
    for (Output &o : wanted)
        if (o.enabled)
            on.append(&o);
        else
            o.priority = 0;
    std::stable_sort(on.begin(), on.end(), [](const Output *a, const Output *b) { return a->priority < b->priority; });
    for (qsizetype i = 0; i < on.size(); ++i)
        on[i]->priority = int(i) + 1;
    place(wanted, side);
    if (wanted != m_outputs)
        apply(wanted, true);
}

void Screens::apply(const QList<Output> &wanted, bool confirm)
{
    if (confirm)
        m_previous = m_outputs;
    m_busy = true;
    emit changed();
    auto *p = new QProcess(this);
    p->setStandardOutputFile(QProcess::nullDevice());
    p->setStandardErrorFile(QProcess::nullDevice());
    connect(p, &QProcess::finished, this, [this, p, confirm](int code, QProcess::ExitStatus status) {
        p->deleteLater();
        m_busy = false;
        if (code != 0 || status != QProcess::NormalExit) {
            App::notify(tr("O KScreen recusou esta configuração."));
        } else if (confirm) {
            m_countdown = 15;
            m_ticker.start();
            emit countdownChanged();
        }
        read();
    });
    p->start(kTool, arguments(wanted));
}

void Screens::keep()
{
    m_ticker.stop();
    m_countdown = 0;
    m_previous.clear();
    emit countdownChanged();
}

void Screens::revert()
{
    if (m_previous.isEmpty())
        return;
    const QList<Output> previous = m_previous;
    keep();
    apply(previous, false);
}

void Screens::setResolution(int id, const QSize &size)
{
    change(id, [&](Output &o) {
        const Mode *best = nullptr;
        for (const Mode &m : std::as_const(o.modes))
            if (m.size == size && (!best || m.refresh > best->refresh))
                best = &m;
        if (best)
            o.modeId = best->id;
    });
}

void Screens::setMode(int id, const QString &modeId)
{
    change(id, [&](Output &o) {
        if (std::any_of(o.modes.cbegin(), o.modes.cend(), [&](const Mode &m) { return m.id == modeId; }))
            o.modeId = modeId;
    });
}

void Screens::setScale(int id, double scale)
{
    change(id, [&](Output &o) { o.scale = qBound(0.5, scale, 4.0); });
}

void Screens::setRotation(int id, int rotation)
{
    if (rotation == 1 || rotation == 2 || rotation == 4 || rotation == 8)
        change(id, [&](Output &o) { o.rotation = rotation; });
}

void Screens::setEnabled(int id, bool enabled)
{
    change(id, [&](Output &o) {
        o.enabled = enabled;
        if (enabled) {
            o.priority = 1000;
            if (o.modeId.isEmpty() && !o.modes.isEmpty())
                o.modeId = o.modes.first().id;
        }
    });
}

void Screens::setPrimary(int id)
{
    // O lado é descrito em relação à principal: ao trocá-la, o lado se inverte e as telas não se movem
    QString side;
    QList<const Output *> on;
    for (const Output &o : std::as_const(m_outputs))
        if (o.enabled)
            on.append(&o);
    if (on.size() == 2)
        side = sideOf(*on.at(0), *on.at(1));
    change(id, [](Output &o) { o.priority = 0; }, side);
}

void Screens::setSide(int id, const QString &side)
{
    if (QStringList{u"left"_s, u"right"_s, u"above"_s, u"below"_s}.contains(side))
        change(id, [](Output &) {}, side);
}
