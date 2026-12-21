// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QVariantList>

struct PulseConnection;

// Volume, entradas e saídas do PipeWire, pela libpulse (a mesma do controle de volume do KDE).
// A biblioteca só é carregada quando a seção Som é aberta, e é solta ao sair.
class Audio : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool watching READ watching WRITE setWatching NOTIFY changed)
    Q_PROPERTY(bool loaded READ loaded NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    // [{ index, id, name, volume, muted, current }]; volume em %
    Q_PROPERTY(QVariantList outputs READ outputs NOTIFY changed)
    Q_PROPERTY(QVariantList inputs READ inputs NOTIFY changed)

public:
    explicit Audio(QObject *parent = nullptr);
    ~Audio() override;
    bool watching() const { return m_pulse != nullptr; }
    void setWatching(bool on);
    bool loaded() const { return m_loaded; }
    bool available() const { return m_available; }
    QVariantList outputs() const { return m_outputs; }
    QVariantList inputs() const { return m_inputs; }

    Q_INVOKABLE void setVolume(bool output, int index, int percent);
    Q_INVOKABLE void setMuted(bool output, int index, bool muted);
    Q_INVOKABLE void setCurrent(bool output, const QString &id);

signals:
    void changed();

private:
    friend struct PulseConnection;
    void update(const QVariantList &outputs, const QVariantList &inputs, bool available);
    PulseConnection *m_pulse = nullptr;
    QVariantList m_outputs, m_inputs;
    bool m_loaded = false, m_available = false;
};
