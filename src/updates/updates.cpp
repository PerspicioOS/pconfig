// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "updates.h"

#include "app/app.h"
#include "apthistory.h"
#include "classify.h"
#include "core/bus.h"
#include "reboot.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSysInfo>
#include <QThreadPool>
#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

static const Bus::Target &packageKit()
{
    static const Bus::Target t = Bus::system(u"org.freedesktop.PackageKit"_s, u"/org/freedesktop/PackageKit"_s, u"org.freedesktop.PackageKit"_s);
    return t;
}

// Quando o APT consultou os repositórios pela última vez, por qualquer programa
static QDateTime lastRefresh()
{
    QDateTime last;
    for (const QString &path : {u"/var/lib/apt/periodic/update-success-stamp"_s, u"/var/lib/apt/lists/partial"_s}) {
        const QDateTime t = QFileInfo(path).lastModified();
        if (t.isValid() && (!last.isValid() || t > last))
            last = t;
    }
    return last;
}

Updates::Updates(QObject *parent)
    : QObject(parent)
    , m_settings(u"Perspicio"_s, u"PConfig"_s)
    , m_recovery(createRecoveryProvider())
    , m_lastCheck(lastRefresh())
{
    m_retry.setSingleShot(true);
    m_retry.setInterval(5000);
    connect(&m_retry, &QTimer::timeout, this, [this] { checkFree(true); });
    m_relist.setSingleShot(true);
    m_relist.setInterval(1000);
    connect(&m_relist, &QTimer::timeout, this, [this] { if (m_open) check(false); });
    QDBusConnection bus = QDBusConnection::systemBus();
    const Bus::Target &pk = packageKit();
    bus.connect(pk.service, pk.path, pk.iface, u"TransactionListChanged"_s, this, SLOT(onTransactionsChanged(QStringList)));
    bus.connect(pk.service, pk.path, pk.iface, u"UpdatesChanged"_s, this, SLOT(onUpdatesChanged()));
    readReboot();
}

void Updates::setActivity(const QString &a)
{
    if (m_activity == a)
        return;
    m_activity = a;
    m_percent = -1;
    m_status.clear();
    m_cancelling = false;
    emit activityChanged();
    emit progressChanged();
}

void Updates::track(PkTransaction *t)
{
    m_transaction = t;
    connect(t, &PkTransaction::progress, this, [this, t](int percent, const QString &status) {
        m_percent = percent;
        QString s = status;
        if (m_activity == "install"_L1 && !t->currentPackage().isEmpty())
            s += u"  "_s + t->currentPackage();
        if (t->downloadRemaining() > 0)
            s += tr("  ·  faltam %1").arg(QLocale().formattedDataSize(t->downloadRemaining(), 1, QLocale::DataSizeTraditionalFormat));
        m_status = s;
        emit progressChanged();
    });
}

void Updates::open()
{
    m_open = true;
    readReboot();
    if (m_autoCheck < 0)
        readAutoCheck();
    if (m_activity.isEmpty() && !m_loaded)
        check(false);
}

// O PackageKit faz uma operação por vez. Se a PStore, o Discover ou outro programa o estiver usando, espera
// a vez, com como desistir. "waited" avisa que os pacotes podem ter mudado enquanto isso.
void Updates::whenFree(std::function<void(bool)> action)
{
    m_waiting = std::move(action);
    m_queued = false;
    checkFree(false);
}

void Updates::checkFree(bool waited)
{
    if (!m_waiting)
        return;
    Bus::call(packageKit(), u"GetTransactionList"_s, {}, this, [this, waited](const Bus::Reply &r) {
        if (!m_waiting)
            return;                 // a pessoa desistiu
        if (!r.ok()) {
            m_waiting = {};
            setActivity({});
            m_error = tr("O serviço de pacotes (PackageKit) não está disponível.");
            m_loaded = true;
            emit itemsChanged();
        } else if (r.value().toStringList().isEmpty()) {
            m_retry.stop();
            const auto action = std::exchange(m_waiting, {});
            m_status.clear();
            emit progressChanged();
            action(waited);
        } else {
            m_queued = true;
            m_status = tr("A PStore ou outro programa está usando os pacotes. A vez chega sozinha quando ele terminar.");
            emit progressChanged();
            m_retry.start();        // garantia, caso o aviso do serviço se perca
        }
    });
}

void Updates::onTransactionsChanged(const QStringList &running)
{
    if (m_waiting && running.isEmpty())
        checkFree(true);
    if (running.isEmpty() && m_activity.isEmpty())
        readReboot();
}

// Outro programa mudou os pacotes ou os catálogos: a lista mostrada ficou velha
void Updates::onUpdatesChanged()
{
    if (!m_activity.isEmpty() || (m_sinceOwn.isValid() && m_sinceOwn.elapsed() < 10000))
        return;                     // foi daqui, e a lista já está sendo ou acabou de ser refeita
    m_loaded = false;
    if (m_open)
        m_relist.start();
}

void Updates::check(bool refresh)
{
    if (!m_activity.isEmpty())
        return;
    if (!refresh) {
        setActivity(u"list"_s);
        list();
        return;
    }
    setActivity(u"refresh"_s);
    whenFree([this](bool) {
        track(PkTransaction::start(u"RefreshCache"_s, {false}, true, this, [this](const PkTransaction::Result &r) {
            if (r.cancelled) {
                setActivity({});
                return;
            }
            m_error = r.ok ? QString() : r.error;
            setActivity(u"list"_s);
            list();
        }));
    });
}

void Updates::list(std::function<void()> then)
{
    m_afterList = std::move(then);
    PkTransaction::start(u"GetUpdates"_s, {QVariant::fromValue(Pk::FilterNone)}, false, this, [this](const PkTransaction::Result &r) {
        m_items.clear();
        m_heldNames.clear();
        m_held = m_heldSecurity = m_storeApps = 0;
        m_totalSize = 0;
        if (!r.ok && m_error.isEmpty())
            m_error = r.error;
        for (const PkPackage &p : r.packages) {
            if (p.info == Pk::Blocked) {
                m_heldNames.append(p.name());
                continue;
            }
            m_items.append(QVariantMap{{u"id"_s, p.id}, {u"name"_s, p.name()}, {u"summary"_s, p.summary},
                                       {u"from"_s, QString()}, {u"to"_s, p.version()}, {u"size"_s, 0.0},
                                       {u"security"_s, p.info == Pk::Security}});
        }
        if (!r.ok)
            finishList();
        else
            classify([this] { if (m_items.isEmpty()) finishList(); else addVersionsAndSizes(); });
    });
}

// Saída de um comando do APT, sem travar a interface; vazia se ele falhar
static void readOutput(QObject *context, const QString &program, const QStringList &args, std::function<void(const QString &)> done)
{
    auto *p = new QProcess(context);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(u"LC_ALL"_s, u"C"_s);            // o formato é lido por programa
    p->setProcessEnvironment(env);
    p->setStandardErrorFile(QProcess::nullDevice());
    const auto finished = [p, done = std::move(done)] {
        p->deleteLater();
        done(QString::fromUtf8(p->readAllStandardOutput()));
    };
    QObject::connect(p, &QProcess::finished, context, finished);
    QObject::connect(p, &QProcess::errorOccurred, context, [finished](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) finished(); });
    p->start(program, args);
}

// Junta o que diz o APT (segurança) e o AppStream (aplicativos), e separa a parte da PStore
void Updates::classify(std::function<void()> then)
{
    const int serial = ++m_serial;
    QStringList names, queries;
    for (const QVariant &v : std::as_const(m_items)) {
        const QString id = v.toMap().value(u"id"_s).toString(), arch = id.section(u';', 2, 2);
        names.append(id.section(u';', 0, 0));
        queries.append(arch.isEmpty() || arch == "all"_L1 ? names.constLast() : names.constLast() + u':' + arch);
    }
    const auto apply = [this, serial, then = std::move(then)](const Classify::Policy &policy, const QSet<QString> &apps) {
        if (serial != m_serial)
            return;
        const QSet<QString> &fixes = policy.security;
        // Sem a PStore, os aplicativos também são atualizados aqui, para ninguém ficar sem atualização
        const bool store = !QStandardPaths::findExecutable(u"pstore"_s).isEmpty();
        QVariantList kept;
        for (const QVariant &v : std::as_const(m_items)) {
            QVariantMap m = v.toMap();
            const QString name = m.value(u"name"_s).toString();
            const bool security = m.value(u"security"_s).toBool() || fixes.contains(name)
                || fixes.contains(name + u':' + m.value(u"id"_s).toString().section(u';', 2, 2));
            const QString area = Classify::area(name);
            const bool app = area == "system"_L1 && apps.contains(name);
            // Correção de segurança nunca depende de abrir outro programa
            if (app && !security && store) {
                ++m_storeApps;
                continue;
            }
            m[u"security"_s] = security;
            m[u"group"_s] = area == "kernel"_L1 ? area : security ? u"security"_s : app ? u"app"_s : area;
            kept.append(m);
        }
        static const QStringList order{u"security"_s, u"kernel"_s, u"driver"_s, u"system"_s, u"app"_s};
        std::stable_sort(kept.begin(), kept.end(), [](const QVariant &a, const QVariant &b) {
            const QVariantMap x = a.toMap(), y = b.toMap();
            const qsizetype rx = order.indexOf(x.value(u"group"_s).toString()), ry = order.indexOf(y.value(u"group"_s).toString());
            return rx != ry ? rx < ry : x.value(u"name"_s).toString() < y.value(u"name"_s).toString();
        });
        m_items = kept;
        for (const QString &name : std::as_const(m_heldNames)) {
            m_held += policy.pending.contains(name) ? 1 : 0;
            m_heldSecurity += fixes.contains(name) ? 1 : 0;
        }
        then();
    };

    const auto finish = [this, names, apply](const QString &output) {
        const Classify::Policy policy = Classify::readPolicy(output);
        QThreadPool::globalInstance()->start([self = QPointer<Updates>(this), names, policy, apply] {
            const QSet<QString> apps = Classify::applications(names);
            QMetaObject::invokeMethod(qApp, [self, policy, apps, apply] { if (self) apply(policy, apps); });
        });
    };
    // O PackageKit não diz nada sobre pacotes retidos com "apt-mark hold": uma correção de segurança
    // poderia ficar de fora sem ninguém saber
    readOutput(this, u"apt-mark"_s, {u"showhold"_s}, [this, queries, finish](const QString &holds) {
        m_heldNames += holds.split(u'\n', Qt::SkipEmptyParts);
        m_heldNames.removeDuplicates();
        const QStringList all = queries + m_heldNames;
        if (all.isEmpty())
            finish({});
        else
            readOutput(this, u"apt-cache"_s, QStringList{u"policy"_s} + all, finish);
    });
}

// O PackageKit não diz a versão instalada junto com a nova: é preciso perguntar à parte
void Updates::addVersionsAndSizes()
{
    QStringList names, ids;
    for (const QVariant &v : std::as_const(m_items)) {
        names.append(v.toMap().value(u"name"_s).toString());
        ids.append(v.toMap().value(u"id"_s).toString());
    }
    names.removeDuplicates();
    PkTransaction::start(u"Resolve"_s, {QVariant::fromValue(Pk::FilterInstalled), names}, false, this,
                         [this, ids](const PkTransaction::Result &r) {
        QHash<QString, QString> versions;
        for (const PkPackage &p : r.packages)
            versions.insert(p.name() + u';' + p.id.section(u';', 2, 2), p.version());
        for (QVariant &v : m_items) {
            QVariantMap m = v.toMap();
            m[u"from"_s] = versions.value(m.value(u"name"_s).toString() + u';' + m.value(u"id"_s).toString().section(u';', 2, 2));
            v = m;
        }
        PkTransaction::start(u"GetDetails"_s, {ids}, false, this, [this](const PkTransaction::Result &d) {
            QHash<QString, qreal> sizes;
            for (const QVariantMap &m : d.packageDetails)
                sizes.insert(m.value(u"package-id"_s).toString(),
                             m.contains(u"download-size"_s) ? m.value(u"download-size"_s).toDouble() : m.value(u"size"_s).toDouble());
            for (QVariant &v : m_items) {
                QVariantMap m = v.toMap();
                m[u"size"_s] = sizes.value(m.value(u"id"_s).toString());
                m_totalSize += m[u"size"_s].toDouble();
                v = m;
            }
            finishList();
        });
    });
}

void Updates::finishList()
{
    m_loaded = true;
    m_lastCheck = lastRefresh();
    readReboot();
    m_sinceOwn.start();
    setActivity({});
    emit itemsChanged();
    if (const auto then = std::exchange(m_afterList, {}))
        then();
}

void Updates::prepare(bool securityOnly)
{
    if (!m_activity.isEmpty())
        return;
    QStringList ids;
    for (const QVariant &v : std::as_const(m_items)) {
        const QVariantMap m = v.toMap();
        if (!securityOnly || m.value(u"security"_s).toBool())
            ids.append(m.value(u"id"_s).toString());
    }
    if (ids.isEmpty())
        return;
    m_planSecurity = securityOnly;
    setActivity(u"plan"_s);
    m_error.clear();
    whenFree([this, ids, securityOnly](bool waited) {
        if (waited) {
            // Os pacotes podem ter mudado: relê a lista antes de calcular
            setActivity(u"list"_s);
            list([this, securityOnly] { prepare(securityOnly); });
            return;
        }
        PkTransaction::start(u"UpdatePackages"_s, {QVariant::fromValue(Pk::OnlyTrusted | Pk::Simulate), ids}, false, this,
                             [this, ids](const PkTransaction::Result &r) {
            if (!r.ok) {
                setActivity({});
                if (!r.cancelled)
                    emit failed(tr("A atualização não pode ser feita agora"), r.error, r.details);
                return;
            }
            QStringList added, removed, changing, needed;
            for (const PkPackage &p : r.packages) {
                if (p.info == Pk::Removing || p.info == Pk::Obsoleting) {
                    removed.append(p.name());
                } else {
                    needed.append(p.id);
                    changing.append(p.name());
                    // Pacotes novos que já estavam na lista (um núcleo novo, por exemplo) não são surpresa
                    if (p.info == Pk::Installing && !ids.contains(p.id))
                        added.append(p.name());
                }
            }
            m_plan = ids;
            m_change = {tr("Atualização do sistema"), changing + removed,
                        std::any_of(needed.cbegin(), needed.cend(), [](const QString &id) { return Classify::area(id.section(u';', 0, 0)) == "kernel"_L1; })};
            // A simulação pode não devolver todos os IDs pedidos.
            QStringList candidates = changing + removed;
            for (const QString &id : ids)
                candidates.append(id.section(u';', 0, 0));
            const bool restart = !Reboot::criticalPackages(candidates).isEmpty();
            const auto ready = [this, added, removed, restart, count = ids.size()](qreal size) {
                setActivity({});
                emit planReady({{u"count"_s, int(count)}, {u"added"_s, added}, {u"removed"_s, removed},
                                {u"size"_s, size}, {u"kernel"_s, m_change.kernel}, {u"restart"_s, restart}});
            };
            if (needed.isEmpty())
                needed = ids;
            PkTransaction::start(u"GetDetails"_s, {needed}, false, this, [ready](const PkTransaction::Result &d) {
                qreal size = 0;
                for (const QVariantMap &m : d.packageDetails)
                    size += m.contains(u"download-size"_s) ? m.value(u"download-size"_s).toDouble() : m.value(u"size"_s).toDouble();
                ready(size);
            });
        });
    });
}

void Updates::discardPlan() { m_plan.clear(); }

void Updates::install()
{
    if (m_plan.isEmpty() || !m_activity.isEmpty())
        return;
    setActivity(u"install"_s);
    whenFree([this](bool waited) {
        if (waited) {
            // O que a pessoa aprovou pode não valer mais: calcula e pergunta de novo
            m_plan.clear();
            App::notify(tr("Outro programa mudou os pacotes. Confira de novo o que será instalado."));
            setActivity(u"list"_s);
            list([this, security = m_planSecurity] { prepare(security); });
            return;
        }
        if (!m_recovery) {
            run();
            return;
        }
        m_recovery->beforeChange(m_change, [this](bool ok, const QString &error) {
            if (ok) {
                run();
                return;
            }
            setActivity({});
            emit failed(tr("Nada foi atualizado"), error, {});
        });
    });
}

void Updates::run()
{
    const QStringList ids = m_plan;
    m_plan.clear();
    // OnlyTrusted: um pacote sem assinatura válida interrompe tudo antes de instalar
    track(PkTransaction::start(u"UpdatePackages"_s, {QVariant::fromValue(Pk::OnlyTrusted), ids}, true, this,
                               [this, ids](const PkTransaction::Result &r) {
        // Mostra o que o sistema realmente tem agora, tenha dado certo ou não
        m_error.clear();
        setActivity(u"list"_s);
        list([this, ids, r] { finishInstall(ids, r); });
    }));
}

// O serviço pode dizer que terminou sem ter instalado: só vale o que saiu da lista de atualizações
void Updates::finishInstall(const QStringList &ids, const PkTransaction::Result &r)
{
    QStringList missing;
    for (const QVariant &v : std::as_const(m_items))
        if (ids.contains(v.toMap().value(u"id"_s).toString()))
            missing.append(v.toMap().value(u"name"_s).toString());
    const bool verified = m_error.isEmpty();        // a lista pôde ser relida
    const bool ok = r.ok && verified && missing.isEmpty();
    if (m_recovery)
        m_recovery->afterChange(m_change, ok);
    // Parte dos pacotes que pedem reinício não avisa o serviço
    QStringList changed;
    if (ok) {
        changed = m_change.packages;
        for (const QString &id : ids)
            changed.append(id.section(u';', 0, 0));
        for (const PkPackage &p : r.packages)
            if (p.info == Pk::Installing || p.info == Pk::Updating || p.info == Pk::Reinstalling
                || p.info == Pk::Downgrading || p.info == Pk::Removing || p.info == Pk::Obsoleting)
                changed.append(p.name());
    }
    const QStringList critical = Reboot::criticalPackages(changed);
    if ((r.ok && r.restartNeeded) || !critical.isEmpty())
        rememberRestart(critical);
    readReboot();
    if (ok)
        emit installed(int(ids.size()));
    else if (r.cancelled)
        App::notify(tr("Atualização cancelada."));
    else if (!r.ok)
        emit failed(tr("A atualização não foi concluída"), r.error, r.details);
    else if (!verified)
        emit failed(tr("Não foi possível conferir a atualização"), m_error, {});
    else
        emit failed(tr("A atualização não foi concluída"),
                    tr("O serviço de pacotes terminou sem informar erro, mas %1 de %2 pacotes continuam na versão antiga. Reinicie o computador e tente de novo.")
                        .arg(missing.size()).arg(ids.size()), missing.join(u", "_s));
    if (!m_history.isEmpty())
        loadHistory();
}

void Updates::cancel()
{
    if (!cancelable())
        return;
    if (m_waiting) {
        m_waiting = {};
        m_retry.stop();
        m_plan.clear();
        setActivity({});
        return;
    }
    m_cancelling = true;
    m_transaction->cancel();
    emit progressChanged();
}

void Updates::readReboot()
{
    updateReboot();
    const int serial = ++m_rebootScanSerial;
    const QPointer<Updates> self(this);
    QThreadPool::globalInstance()->start([self, serial] {
        const QStringList packages = Reboot::installedSinceBoot(Reboot::bootTime());
        QMetaObject::invokeMethod(qApp, [self, serial, packages] {
            if (self && serial == self->m_rebootScanSerial && !packages.isEmpty())
                self->rememberRestart(packages);
        }, Qt::QueuedConnection);
    });
    // No Debian, uma correção do kernel pode manter o nome do pacote e do arquivo: só a versão do pacote
    // mostra que o núcleo em uso é o antigo
    const QString running = Reboot::runningBuild();
    if (running.isEmpty())
        return;
    auto *p = new QProcess(this);
    p->setStandardErrorFile(QProcess::nullDevice());
    connect(p, &QProcess::finished, this, [this, p, running](int code) {
        p->deleteLater();
        const QString installed = QString::fromLatin1(p->readAllStandardOutput()).trimmed();
        const bool old = code == 0 && !installed.isEmpty() && Reboot::compareVersions(installed, running) > 0;
        if (old != m_rebootKernelBuild) {
            m_rebootKernelBuild = old;
            updateReboot();
        }
    });
    connect(p, &QProcess::errorOccurred, p, &QObject::deleteLater);
    p->start(u"dpkg-query"_s, {u"-W"_s, u"-f=${Version}"_s, u"linux-image-"_s + QSysInfo::kernelVersion()});
}

void Updates::updateReboot()
{
    const Reboot::State s = Reboot::check();
    const QString boot = Reboot::bootId();
    const bool asked = !boot.isEmpty() && m_settings.value("updates/restartBoot").toString() == boot;
    QStringList packages = s.packages;
    if (asked)
        packages += m_settings.value("updates/restartPackages").toStringList();
    packages.removeDuplicates();
    const bool needed = s.needed || asked || m_rebootKernelBuild;
    const QString reason = !needed ? QString()
                   : !s.kernel.isEmpty() ? tr("O kernel %1 já está instalado e passa a ser usado depois de reiniciar.").arg(s.kernel)
                   : m_rebootKernelBuild ? tr("Uma correção do kernel já está instalada e passa a ser usada depois de reiniciar.")
                   : !packages.isEmpty() ? tr("Para terminar a atualização de: %1.").arg(packages.mid(0, 6).join(u", "_s))
                                         : tr("Para terminar atualizações já instaladas.");
    if (needed == m_rebootNeeded && reason == m_rebootReason)
        return;
    m_rebootNeeded = needed;
    m_rebootReason = reason;
    emit rebootChanged();
}

void Updates::rememberRestart(const QStringList &packages)
{
    const QString boot = Reboot::bootId();
    if (boot.isEmpty())
        return;
    QStringList all = packages;
    if (m_settings.value("updates/restartBoot").toString() == boot)
        all += m_settings.value("updates/restartPackages").toStringList();
    all.removeDuplicates();
    all.sort();
    if (m_settings.value("updates/restartBoot").toString() != boot
        || m_settings.value("updates/restartPackages").toStringList() != all) {
        m_settings.setValue("updates/restartBoot", boot);
        m_settings.setValue("updates/restartPackages", all);
        m_settings.sync();
    }
    updateReboot();
}

void Updates::restartNow()
{
    if (!m_rebootNeeded || !m_activity.isEmpty() || m_restartRequestPending)
        return;
    m_restartRequestPending = true;
    // Não reinicia enquanto a PStore/PConfig estiver usando o PackageKit.
    Bus::call(packageKit(), u"GetTransactionList"_s, {}, this, [this](const Bus::Reply &r) {
        if (!r.ok() || !r.value().toStringList().isEmpty() || !m_activity.isEmpty()) {
            m_restartRequestPending = false;
            App::notify(tr("Não foi possível confirmar que as atualizações terminaram. Tente reiniciar mais tarde."));
            return;
        }
        const auto finished = [this](const Bus::Reply &reply) {
            m_restartRequestPending = false;
            if (!reply.ok())
                App::notify(tr("Não foi possível reiniciar: %1").arg(reply.error));
        };
        // Mesmo caminho usado pela shell: encerra a sessão antes de reiniciar.
        Bus::call(Bus::session(u"org.kde.Shutdown"_s, u"/Shutdown"_s, u"org.kde.Shutdown"_s),
                  u"logoutAndReboot"_s, {}, this, [this, finished](const Bus::Reply &reply) {
            const QString name = reply.errorName;
            if (!reply.ok() && (name.endsWith("ServiceUnknown"_L1) || name.endsWith("NameHasNoOwner"_L1)
                              || name.endsWith("UnknownMethod"_L1) || name.endsWith("UnknownObject"_L1))) {
                // Em outras sessões, usa a reinicialização normal do logind,
                // respeitando autorização e inibidores. Nunca usa --force.
                Bus::call(Bus::system(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s),
                          u"Reboot"_s, {true}, this, finished, true);
            } else {
                finished(reply);
            }
        });
    });
}

int Updates::parsePeriodic(const QString &dump, const QString &key)
{
    // APT::Periodic::Update-Package-Lists "1";   (a última ocorrência vale)
    int days = 0;
    const QString prefix = u"APT::Periodic::"_s + key + u" \""_s;
    for (const QString &line : dump.split(u'\n')) {
        if (!line.startsWith(prefix, Qt::CaseInsensitive))
            continue;
        const QString value = line.mid(prefix.size()).section(u'"', 0, 0);
        static const QRegularExpression number(u"^(\\d+)([smhd]?)\\z"_s);
        if (value == "always"_L1) {
            days = 1;
        } else if (const auto m = number.match(value); m.hasMatch()) {
            const int n = m.captured(1).toInt();
            days = n == 0 ? 0 : m.captured(2).isEmpty() || m.captured(2) == "d"_L1 ? n : 1;
        } else {
            days = 0;
        }
    }
    return days;
}

void Updates::readAutoCheck()
{
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p] {
        const QString dump = QString::fromUtf8(p->readAllStandardOutput());
        p->deleteLater();
        // "APT::Periodic::Enable 0" desliga tudo
        const bool enabled = !dump.contains("APT::Periodic::Enable \"0\""_L1);
        m_autoCheck = enabled ? parsePeriodic(dump, u"Update-Package-Lists"_s) : 0;
        m_autoInstall = enabled && parsePeriodic(dump, u"Unattended-Upgrade"_s) > 0
            && QFileInfo::exists(u"/usr/bin/unattended-upgrade"_s);
        emit autoCheckChanged();
    });
    connect(p, &QProcess::errorOccurred, this, [this, p] {
        p->deleteLater();
        m_autoCheck = 0;
        emit autoCheckChanged();
    });
    p->start(u"apt-config"_s, {u"dump"_s, u"APT::Periodic"_s});

    Bus::call(Bus::system(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, u"org.freedesktop.systemd1.Manager"_s),
              u"GetUnitFileState"_s, {u"apt-daily.timer"_s}, this, [this](const Bus::Reply &r) {
        m_timerActive = !r.ok() || r.value().toString().startsWith("enabled"_L1);
        emit autoCheckChanged();
    });
}

void Updates::setAutoCheck(int days)
{
    if (days == m_autoCheck || (days != 0 && days != 1 && days != 7))
        return;
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p](int code) {
        p->deleteLater();
        // 126 e 127: senha não informada ou negada
        if (code == 126 || code == 127)
            App::notify(tr("A autorização não foi concedida. Nada foi alterado."));
        else if (code != 0)
            App::notify(tr("Não foi possível salvar a preferência do APT."));
        readAutoCheck();
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        p->deleteLater();
        App::notify(tr("O pkexec não está instalado: não há como pedir a autorização."));
        emit autoCheckChanged();
    });
    p->start(u"pkexec"_s, {QStringLiteral(PCONFIG_HELPER), QString::number(days)});
}

void Updates::loadHistory()
{
    m_history.clear();
    for (const AptEntry &e : AptHistory::read(60)) {
        const auto list = [](const QList<AptEntry::Package> &packages) {
            QStringList out;
            for (const AptEntry::Package &p : packages)
                out.append(p.from.isEmpty() ? p.name + u" "_s + p.to : p.name + u"  "_s + p.from + u" → "_s + p.to);
            return out;
        };
        m_history.append(QVariantMap{{u"when"_s, e.when}, {u"upgraded"_s, list(e.upgraded)}, {u"installed"_s, list(e.installed)},
                                     {u"removed"_s, list(e.removed)}, {u"error"_s, e.error},
                                     {u"source"_s, e.packageKit() ? tr("Interface gráfica") : e.commandLine.isEmpty() ? QString() : e.commandLine.section(u' ', 0, 0).section(u'/', -1)}});
    }
    emit historyChanged();
}
