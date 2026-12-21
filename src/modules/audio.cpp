// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "audio.h"

#include <QHash>
#include <QLibrary>
#include <pulse/pulseaudio.h>

using namespace Qt::StringLiterals;

#define PULSE_FUNCTIONS(F) \
    F(threaded_mainloop_new) F(threaded_mainloop_start) F(threaded_mainloop_stop) F(threaded_mainloop_free) \
    F(threaded_mainloop_lock) F(threaded_mainloop_unlock) F(threaded_mainloop_get_api) \
    F(context_new) F(context_connect) F(context_disconnect) F(context_unref) F(context_get_state) \
    F(context_set_state_callback) F(context_set_subscribe_callback) F(context_subscribe) \
    F(context_get_server_info) F(context_get_sink_info_list) F(context_get_source_info_list) \
    F(context_set_sink_volume_by_index) F(context_set_sink_mute_by_index) F(context_set_default_sink) \
    F(context_set_source_volume_by_index) F(context_set_source_mute_by_index) F(context_set_default_source) \
    F(operation_unref) F(cvolume_scale) F(cvolume_max)

struct PulseConnection
{
#define DECLARE(name) decltype(&pa_##name) name = nullptr;
    PULSE_FUNCTIONS(DECLARE)
#undef DECLARE
    Audio *owner;
    QLibrary library{u"pulse"_s, 0};
    pa_threaded_mainloop *loop = nullptr;
    pa_context *context = nullptr;
    // Usados só na thread da libpulse
    QVariantList sinks, sources;
    QString defaultSink, defaultSource;
    QHash<quint64, pa_cvolume> volumes;     // também lidos pela interface, sob a trava do loop

    explicit PulseConnection(Audio *a) : owner(a) {}

    bool open()
    {
        library.setLoadHints(QLibrary::ResolveAllSymbolsHint);
#define RESOLVE(name) if (!(name = reinterpret_cast<decltype(name)>(library.resolve("pa_" #name)))) return false;
        PULSE_FUNCTIONS(RESOLVE)
#undef RESOLVE
        loop = threaded_mainloop_new();
        context = context_new(threaded_mainloop_get_api(loop), "PConfig");
        context_set_state_callback(context, onState, this);
        return context_connect(context, nullptr, PA_CONTEXT_NOAUTOSPAWN, nullptr) >= 0 && threaded_mainloop_start(loop) >= 0;
    }
    ~PulseConnection()
    {
        if (!loop)
            return;
        threaded_mainloop_stop(loop);
        context_set_state_callback(context, nullptr, nullptr);
        context_disconnect(context);
        context_unref(context);
        threaded_mainloop_free(loop);
        library.unload();
    }
    void done(pa_operation *o) { if (o) operation_unref(o); }

    static void onState(pa_context *c, void *data)
    {
        auto *self = static_cast<PulseConnection *>(data);
        const pa_context_state_t state = self->context_get_state(c);
        if (state == PA_CONTEXT_READY) {
            self->context_set_subscribe_callback(c, [](pa_context *, pa_subscription_event_type_t, uint32_t, void *d) {
                static_cast<PulseConnection *>(d)->refresh();
            }, self);
            self->done(self->context_subscribe(c, pa_subscription_mask_t(PA_SUBSCRIPTION_MASK_SINK | PA_SUBSCRIPTION_MASK_SOURCE | PA_SUBSCRIPTION_MASK_SERVER), nullptr, nullptr));
            self->refresh();
        } else if (state == PA_CONTEXT_FAILED || state == PA_CONTEXT_TERMINATED) {
            self->publish(false);
        }
    }
    void refresh()
    {
        done(context_get_server_info(context, [](pa_context *, const pa_server_info *i, void *d) {
            auto *self = static_cast<PulseConnection *>(d);
            if (i) {
                self->defaultSink = QString::fromUtf8(i->default_sink_name);
                self->defaultSource = QString::fromUtf8(i->default_source_name);
            }
            self->sinks.clear();
            self->sources.clear();
        }, this));
        done(context_get_sink_info_list(context, [](pa_context *, const pa_sink_info *i, int eol, void *d) {
            auto *self = static_cast<PulseConnection *>(d);
            if (!eol && i)
                self->add(self->sinks, true, i->index, i->name, i->description, i->volume, i->mute, self->defaultSink);
        }, this));
        done(context_get_source_info_list(context, [](pa_context *, const pa_source_info *i, int eol, void *d) {
            auto *self = static_cast<PulseConnection *>(d);
            if (eol)
                self->publish(true);
            // "Monitor de…" é a cópia de uma saída, não um microfone
            else if (i && i->monitor_of_sink == PA_INVALID_INDEX)
                self->add(self->sources, false, i->index, i->name, i->description, i->volume, i->mute, self->defaultSource);
        }, this));
    }
    void add(QVariantList &list, bool output, uint32_t index, const char *name, const char *description, const pa_cvolume &volume, int mute, const QString &current)
    {
        const QString id = QString::fromUtf8(name);
        for (const QVariant &v : std::as_const(list))       // duas leituras podem se cruzar
            if (v.toMap().value(u"index"_s).toUInt() == index)
                return;
        volumes.insert(quint64(index) << 1 | (output ? 1 : 0), volume);
        list.append(QVariantMap{{u"index"_s, index}, {u"id"_s, id}, {u"name"_s, QString::fromUtf8(description)}, {u"muted"_s, mute != 0},
                                {u"volume"_s, qRound(cvolume_max(&volume) * 100.0 / PA_VOLUME_NORM)}, {u"current"_s, id == current}});
    }
    void publish(bool ok)
    {
        QMetaObject::invokeMethod(owner, [o = owner, a = sinks, b = sources, ok] { o->update(a, b, ok); }, Qt::QueuedConnection);
    }
};

Audio::Audio(QObject *parent) : QObject(parent) {}
Audio::~Audio() { delete m_pulse; }

void Audio::setWatching(bool on)
{
    if (on == watching())
        return;
    if (on) {
        m_pulse = new PulseConnection(this);
        if (!m_pulse->open())
            update({}, {}, false);
    } else {
        delete m_pulse;
        m_pulse = nullptr;
    }
    emit changed();
}

void Audio::update(const QVariantList &outputs, const QVariantList &inputs, bool available)
{
    if (!m_pulse)
        return;
    m_loaded = true;
    m_available = available;
    m_outputs = outputs;
    m_inputs = inputs;
    emit changed();
}

void Audio::setVolume(bool output, int index, int percent)
{
    if (!m_pulse || !m_available)
        return;
    PulseConnection &p = *m_pulse;
    p.threaded_mainloop_lock(p.loop);
    const quint64 key = quint64(uint(index)) << 1 | (output ? 1 : 0);
    if (p.volumes.contains(key)) {
        // Escala os canais juntos: o equilíbrio entre esquerda e direita é mantido
        pa_cvolume v = p.volumes.value(key);
        p.cvolume_scale(&v, pa_volume_t(qRound(PA_VOLUME_NORM * qBound(0, percent, 100) / 100.0)));
        p.done((output ? p.context_set_sink_volume_by_index : p.context_set_source_volume_by_index)(p.context, uint32_t(index), &v, nullptr, nullptr));
    }
    p.threaded_mainloop_unlock(p.loop);
}

void Audio::setMuted(bool output, int index, bool muted)
{
    if (!m_pulse || !m_available)
        return;
    PulseConnection &p = *m_pulse;
    p.threaded_mainloop_lock(p.loop);
    p.done((output ? p.context_set_sink_mute_by_index : p.context_set_source_mute_by_index)(p.context, uint32_t(index), muted, nullptr, nullptr));
    p.threaded_mainloop_unlock(p.loop);
}

void Audio::setCurrent(bool output, const QString &id)
{
    if (!m_pulse || !m_available)
        return;
    PulseConnection &p = *m_pulse;
    p.threaded_mainloop_lock(p.loop);
    p.done((output ? p.context_set_default_sink : p.context_set_default_source)(p.context, id.toUtf8().constData(), nullptr, nullptr));
    p.threaded_mainloop_unlock(p.loop);
}
