// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QPoint>
#include <QQmlEngine>
#include <QSize>
#include <QTimer>
#include <QVariantList>

// Monitores, pelo KScreen (kscreen-doctor, a ferramenta de linha de comando que vem com ele).
// Toda mudança vale por 15 segundos: sem confirmação, a tela volta ao que era.
class Screens : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool loaded READ loaded NOTIFY changed)
    // [{ id, name, enabled, primary, scale, rotation, width, height, modeId, refresh, resolutions, rates, side }]
    Q_PROPERTY(QVariantList list READ list NOTIFY changed)
    Q_PROPERTY(int countdown READ countdown NOTIFY countdownChanged)    // 0: nada a confirmar
    Q_PROPERTY(bool busy READ busy NOTIFY changed)

public:
    explicit Screens(QObject *parent = nullptr);
    ~Screens() override;
    bool available() const;
    bool loaded() const { return m_loaded; }
    QVariantList list() const { return m_view; }
    int countdown() const { return m_countdown; }
    bool busy() const { return m_busy; }

    Q_INVOKABLE void read();
    Q_INVOKABLE void setResolution(int id, const QSize &size);          // mantém a melhor taxa disponível
    Q_INVOKABLE void setMode(int id, const QString &modeId);
    Q_INVOKABLE void setScale(int id, double scale);
    Q_INVOKABLE void setRotation(int id, int rotation);                 // 1 normal, 2 esquerda, 4 invertida, 8 direita
    Q_INVOKABLE void setEnabled(int id, bool enabled);
    Q_INVOKABLE void setPrimary(int id);
    Q_INVOKABLE void setSide(int id, const QString &side);              // left, right, above, below da principal
    Q_INVOKABLE void keep();
    Q_INVOKABLE void revert();

    struct Mode { QString id; QSize size; double refresh = 0; };
    struct Output
    {
        int id = 0;
        QString name, modeId;
        bool enabled = false;
        int priority = 0, rotation = 1;
        double scale = 1;
        QPoint pos;
        QList<Mode> modes;
        const Mode *mode() const;
        QSize logicalSize() const;
        bool operator==(const Output &o) const
        {
            return id == o.id && modeId == o.modeId && enabled == o.enabled && priority == o.priority && rotation == o.rotation
                && qFuzzyCompare(scale, o.scale) && pos == o.pos;
        }
    };
    static QList<Output> parse(const QByteArray &json);
    static QStringList arguments(const QList<Output> &outputs);
    static QString sideOf(const Output &output, const Output &primary);
    // Encosta a segunda tela na principal, sem buraco nem sobreposição, e leva o canto para (0, 0)
    static void place(QList<Output> &outputs, const QString &side);

signals:
    void changed();
    void countdownChanged();

private:
    void apply(const QList<Output> &wanted, bool confirm);
    void change(int id, const std::function<void(Output &)> &edit, const QString &side = {});
    void buildView();
    QList<Output> m_outputs, m_previous;
    QVariantList m_view;
    QTimer m_ticker, m_reread;
    int m_countdown = 0;
    bool m_loaded = false, m_busy = false;
};
