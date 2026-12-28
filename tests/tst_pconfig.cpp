// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "modules/applications.h"
#include "modules/input.h"
#include "modules/network.h"
#include "modules/power.h"
#include "modules/region.h"
#include "modules/screens.h"
#include "modules/system.h"
#include "modules/users.h"
#include "updates/apthistory.h"
#include "updates/classify.h"
#include "updates/reboot.h"
#include "updates/recovery.h"
#include "updates/updates.h"

#include <QTemporaryDir>
#include <KConfig>
#include <KConfigGroup>
#include <QTest>
#include <crypt.h>
#include <zlib.h>

using namespace Qt::StringLiterals;

class TestPConfig : public QObject
{
    Q_OBJECT
    QTemporaryDir m_home;
private slots:
    // Nenhum teste pode ler ou gravar as configurações de quem o executa, nem falar com a sessão
    void initTestCase()
    {
        QVERIFY(m_home.isValid());
        qputenv("XDG_CONFIG_HOME", m_home.path().toLocal8Bit());
        qputenv("XDG_CONFIG_DIRS", m_home.filePath(u"sistema"_s).toLocal8Bit());
        qputenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/nao-existe");
        qputenv("DBUS_SYSTEM_BUS_ADDRESS", "unix:path=/nao-existe");
        QVERIFY(QDir(m_home.path()).mkpath(u"sistema"_s));
        QFile f(m_home.filePath(u"sistema/powerdevilrc"_s));        // padrão da distribuição
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write("[Battery][Display]\nTurnOffDisplayIdleTimeoutSec=240\n") > 0);
    }

    // ---------- Energia ----------
    void power()
    {
        Power p;
        const QVariantMap ac = p.ac(), battery = p.battery(), general = p.general();
        QCOMPARE(ac[u"dim"_s].toInt(), 300);
        QCOMPARE(ac[u"screenOff"_s].toInt(), 600);
        QCOMPARE(battery[u"screenOff"_s].toInt(), 240);
        QCOMPARE(ac[u"locked"_s].toInt(), 60);
        QCOMPARE(ac[u"button"_s].toInt(), int(Power::Ask));
        QVERIFY(ac[u"lidIgnored"_s].toBool() && !ac[u"lockFirst"_s].toBool());
        QCOMPARE(general[u"low"_s].toInt(), 10);
        QCOMPARE(general[u"critical"_s].toInt(), 5);
        QVERIFY(!p.customized());

        p.setDim(u"AC"_s, 0);
        p.setScreenOff(u"Battery"_s, 120);
        p.setLocked(u"AC"_s, 0);
        p.setLockFirst(u"AC"_s, true);
        p.setLidIgnored(u"AC"_s, false);
        p.setButton(u"Battery"_s, Power::Lock);
        p.setLow(20);
        p.setCritical(10);
        p.setCriticalAction(Power::Shutdown);
        p.setPauseMedia(false);
        QCOMPARE(p.ac()[u"dim"_s].toInt(), 0);
        QCOMPARE(p.ac()[u"locked"_s].toInt(), 0);
        QVERIFY(p.ac()[u"lockFirst"_s].toBool() && !p.ac()[u"lidIgnored"_s].toBool());
        QVERIFY(p.customized());
        // Nomes e números que o PowerDevil lê
        const KConfig file(m_home.filePath(u"powerdevilrc"_s), KConfig::SimpleConfig);
        const KConfigGroup display = file.group(u"AC"_s).group(u"Display"_s), sleep = file.group(u"Battery"_s).group(u"SuspendAndShutdown"_s);
        QCOMPARE(display.readEntry("DimDisplayWhenIdle"), u"false"_s);
        QCOMPARE(display.readEntry("TurnOffDisplayIdleTimeoutWhenLockedSec"), u"0"_s);
        QCOMPARE(sleep.readEntry("PowerButtonAction"), u"32"_s);
        QCOMPARE(file.group(u"BatteryManagement"_s).readEntry("BatteryCriticalAction"), u"8"_s);

        // Pedidos sem sentido são ignorados
        p.setLow(10);                                   // não pode ficar no nível crítico
        p.setCritical(20);
        p.setCriticalAction(Power::Lock);
        p.setButton(u"AC"_s, 4);
        p.setButton(u"AC"_s, Power::Hibernate);         // este computador não hiberna
        p.setSleepMode(u"AC"_s, 3);
        p.setSourceProfile(u"AC"_s, u"inexistente"_s);
        p.setDim(u"Outra"_s, 60);
        QCOMPARE(p.general()[u"low"_s].toInt(), 20);
        QCOMPARE(p.general()[u"critical"_s].toInt(), 10);
        QCOMPARE(p.general()[u"criticalAction"_s].toInt(), int(Power::Shutdown));
        QCOMPARE(p.ac()[u"button"_s].toInt(), int(Power::Ask));

        // Volta ao padrão da distribuição e mantém o que não é desta página
        { KConfig other(m_home.filePath(u"powerdevilrc"_s), KConfig::SimpleConfig); other.group(u"Outro"_s).writeEntry("Fica", 1); QVERIFY(other.sync()); }
        p.reload();
        p.restoreDefaults();
        QVERIFY(!p.customized());
        QCOMPARE(p.ac(), ac);
        QCOMPARE(p.battery(), battery);
        QCOMPARE(p.general(), general);
        QCOMPARE(KConfig(m_home.filePath(u"powerdevilrc"_s), KConfig::SimpleConfig).group(u"Outro"_s).readEntry("Fica", 0), 1);
    }

    // ---------- Atualizações ----------
    void areas()
    {
        for (const char *k : {"linux-image-amd64", "linux-image-6.12.48+deb13-amd64", "linux-headers-amd64", "linux-libc-dev", "linux-base", "linux-generic"})
            QCOMPARE(Classify::area(QLatin1StringView(k)), u"kernel"_s);
        for (const char *d : {"firmware-iwlwifi", "intel-microcode", "nvidia-driver", "mesa-vulkan-drivers", "xserver-xorg-video-intel", "broadcom-sta-dkms", "v4l2loopback-dkms"})
            QCOMPARE(Classify::area(QLatin1StringView(d)), u"driver"_s);
        for (const char *o : {"openssl", "mesa-utils", "linuxlogo", "libreoffice-writer", "linux-baseado"})
            QCOMPARE(Classify::area(QLatin1StringView(o)), u"system"_s);
        QVERIFY(Classify::needsRestart(u"linux-image-amd64"_s) && Classify::needsRestart(u"intel-microcode"_s));
        QVERIFY(!Classify::needsRestart(u"linux-libc-dev"_s) && !Classify::needsRestart(u"openssl"_s) && !Classify::needsRestart(u"printer-driver-hpcups"_s));
    }
    void desktopRestarts()
    {
        for (const QString &name : {u"perspicio-kwin-fix"_s, u"kwin-wayland:amd64"_s, u"kwin-common"_s,
                                    u"kwin-data"_s, u"libkwin6"_s, u"plasma-workspace"_s, u"perspicio-shell"_s})
            QVERIFY2(Classify::needsRestart(name), qPrintable(name));
        for (const QString &name : {u"pconfig"_s, u"pstore"_s, u"pimage"_s, u"qml6-module-perspicio-ui"_s,
                                    u"perspicio-core"_s, u"linux-headers-amd64:amd64"_s, u"kwin-decoration-example"_s})
            QVERIFY2(!Classify::needsRestart(name), qPrintable(name));
        QCOMPARE(Reboot::criticalPackages({u"pconfig"_s, u"perspicio-kwin-fix"_s, u"kwin-wayland:amd64"_s,
                                          u"kwin-wayland"_s}), (QStringList{u"kwin-wayland"_s, u"perspicio-kwin-fix"_s}));
        QVERIFY(!Pk::requiresRestart(0) && !Pk::requiresRestart(1) && !Pk::requiresRestart(2));
        QVERIFY(Pk::requiresRestart(3) && Pk::requiresRestart(4) && Pk::requiresRestart(5) && Pk::requiresRestart(6));
        QVERIFY(!Pk::requiresRestart(7));
    }
    void dpkgRestartLog()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QDateTime boot = QDateTime::currentDateTime().addSecs(-600);
        const auto at = [&](int seconds, const QByteArray &entry) {
            return boot.addSecs(seconds).toString(u"yyyy-MM-dd HH:mm:ss"_s).toLatin1() + ' ' + entry + '\n';
        };
        const QByteArray log = at(-10, "status installed kwin-x11:amd64 6.3")
            + at(10, "status unpacked kwin-common:amd64 6.3")
            + at(20, "status half-configured kwin-data:amd64 6.3")
            + at(21, "status installed pconfig:amd64 0.1.3")
            + at(22, "status installed qml6-module-perspicio-ui:amd64 0.1.4")
            + at(30, "status installed perspicio-kwin-fix:all 0.1.2")
            + at(31, "status installed perspicio-kwin-fix:all 0.1.2");
        QFile f(dir.filePath(u"dpkg.log"_s));
        QVERIFY(f.open(QIODevice::WriteOnly));
        QCOMPARE(f.write(log), log.size());
        f.close();
        const gzFile gz = gzopen(qPrintable(dir.filePath(u"dpkg.log.1.gz"_s)), "wb");
        QVERIFY(gz);
        const QByteArray rotated = at(1, "status installed kwin-wayland:amd64 6.3");
        QCOMPARE(gzwrite(gz, rotated.constData(), unsigned(rotated.size())), int(rotated.size()));
        QCOMPARE(gzclose(gz), Z_OK);
        QCOMPARE(Reboot::installedSinceBoot(boot, dir.path()), (QStringList{u"kwin-wayland"_s, u"perspicio-kwin-fix"_s}));
        QVERIFY(Reboot::installedSinceBoot(boot.addSecs(60), dir.path()).isEmpty());
        QVERIFY(Reboot::installedSinceBoot(QDateTime(), dir.path()).isEmpty());
        QCOMPARE(Reboot::bootTime(u"cpu 1 2 3\nbtime 1760000000\nprocesses 91\n"_s).toSecsSinceEpoch(), qint64(1760000000));
        QVERIFY(!Reboot::bootTime(u"invalid"_s).isValid());
    }
    void securityFixes()
    {
        const QString main = u"        500 http://deb.debian.org/debian trixie/main amd64 Packages\n"_s,
            sec = u"        500 http://security.debian.org/debian-security trixie-security/main amd64 Packages\n"_s,
            own = u"        500 https://repo.example perspicio-security/main amd64 Packages\n"_s, status = u"        100 /var/lib/dpkg/status\n"_s;
        const auto package = [](const QString &name, const QString &candidate, const QString &table) {
            return name + u":\n  Installed: 1\n  Candidate: "_s + candidate + u"\n  Version table:\n"_s + table;
        };
        const QString policy =
            // nos dois repositórios, com o comum primeiro: o caso que o PackageKit não vê
            package(u"sed"_s, u"2"_s, u"     2 500\n"_s + main + sec + u" *** 1 500\n"_s + main + status)
            // a versão nova é comum, mas passa por cima de uma correção ainda não instalada
            + package(u"linux-image-amd64"_s, u"3"_s, u"     3 500\n"_s + main + u"     2 500\n"_s + sec + u" *** 1 500\n"_s + main + status)
            // a correção é mais antiga que a instalada
            + package(u"vim"_s, u"3"_s, u"     3 500\n"_s + main + u" *** 2 500\n"_s + main + status + u"     1 500\n"_s + sec)
            // a versão com correção não é a que o sistema vai instalar
            + package(u"nano"_s, u"2"_s, u"     3 100\n"_s + sec + u"     2 500\n"_s + main + u" *** 1 100\n"_s + status)
            + package(u"libc6:i386"_s, u"2"_s, u"     2 500\n"_s + sec + u" *** 1 500\n"_s + main + status)
            // o futuro repositório do Perspicio OS, sem nenhum código a mais
            + package(u"pconfig"_s, u"2"_s, u"     2 500\n"_s + own + u" *** 1 100\n"_s + status);
        const Classify::Policy result = Classify::readPolicy(policy + package(u"emdia"_s, u"1"_s, u" *** 1 500\n"_s + sec + status));
        QCOMPARE(result.security, (QSet<QString>{u"sed"_s, u"linux-image-amd64"_s, u"libc6:i386"_s, u"pconfig"_s}));
        QCOMPARE(result.pending, result.security + QSet<QString>({u"vim"_s, u"nano"_s}));
    }
    void applications()
    {
        QTemporaryDir dir;
        const auto put = [&](const QString &path, const QByteArray &data) {
            QVERIFY(QDir().mkpath(QFileInfo(dir.filePath(path)).path()));
            QFile f(dir.filePath(path));
            QVERIFY(f.open(QIODevice::WriteOnly) && f.write(data) == data.size());
        };
        const QByteArray shortcut = "/.\n/usr/share/applications/x.desktop\n";
        put(u"var/lib/dpkg/info/gimp.list"_s, shortcut);
        put(u"var/lib/dpkg/info/vlc:amd64.list"_s, shortcut);
        put(u"var/lib/dpkg/info/im-config.list"_s, shortcut);          // atalho, mas fora do catálogo: sistema
        put(u"var/lib/dpkg/info/libpng.list"_s, "/.\n/usr/lib/libpng.so\n");
        put(u"var/lib/swcatalog/yaml/a.yml"_s, "---\nFile: DEP-11\n---\nType: desktop-application\nPackage: gimp\nDescription:\n  C: |\n    Package: im-config\n"
                                               "---\nType: addon\nPackage: im-config\n---\nPackage: vlc\nType: desktop-application\n---\nType: desktop-application\nPackage: libpng\n");
        QCOMPARE(Classify::applications({u"gimp"_s, u"vlc"_s, u"im-config"_s, u"libpng"_s, u"nada"_s}, dir.path()), (QSet<QString>{u"gimp"_s, u"vlc"_s}));
    }
    void defaultTypes()
    {
        const QStringList main{u"image/png"_s, u"image/jpeg"_s, u"image/tiff"_s};
        const auto follows = [](const QString &t) { return t != "image/x-tga"_L1; };       // TGA: escolha à parte da pessoa
        QCOMPARE(Applications::typesFor(main, u"image/"_s, {u"image/jpeg"_s, u"image/png"_s, u"image/x-tga"_s, u"image/avif"_s, u"application/pdf"_s}, follows),
                 (QStringList{u"image/png"_s, u"image/jpeg"_s, u"image/avif"_s}));
        QCOMPARE(Applications::typesFor({u"text/plain"_s}, u"text/"_s, {u"text/plain"_s, u"text/html"_s, u"text/markdown"_s}, [](const QString &) { return true; }),
                 (QStringList{u"text/plain"_s, u"text/markdown"_s}));
    }
    void periodic()
    {
        const QString k = u"Update-Package-Lists"_s;
        QCOMPARE(Updates::parsePeriodic(u""_s, k), 0);
        QCOMPARE(Updates::parsePeriodic(u"APT::Periodic \"\";\nAPT::Periodic::Update-Package-Lists \"1\";\nAPT::Periodic::Unattended-Upgrade \"0\";"_s, k), 1);
        QCOMPARE(Updates::parsePeriodic(u"APT::Periodic::Update-Package-Lists \"always\";"_s, k), 1);
        QCOMPARE(Updates::parsePeriodic(u"APT::Periodic::Update-Package-Lists \"7d\";"_s, k), 7);
        QCOMPARE(Updates::parsePeriodic(u"APT::Periodic::Update-Package-Lists \"12h\";"_s, k), 1);
        QCOMPARE(Updates::parsePeriodic(u"APT::Periodic::Update-Package-Lists \"1\";\nAPT::Periodic::Update-Package-Lists \"0\";"_s, k), 0);
    }
    void history()
    {
        const QByteArray log = "\nStart-Date: 2026-12-20  10:00:00\nCommandline: apt upgrade\nRequested-By: ana (1000)\n"
            "Upgrade: vim:amd64 (2:9.0, 2:9.1), libc6:amd64 (2.41-1, 2.41-2)\nEnd-Date: 2026-12-20  10:00:09\n"
            "\nStart-Date: 2026-12-21  11:00:00\nCommandline: packagekit role='update-packages'\n"
            "Install: linux-image-6.12.9+deb13-amd64:amd64 (6.12.9-1, automatic)\nRemove: velho:amd64 (1.0)\nError: Sub-process /usr/bin/dpkg returned an error code (1)\n";
        QTemporaryDir dir;
        QFile f(dir.filePath(u"history.log"_s));
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(log) == log.size());
        f.close();
        const gzFile gz = gzopen(qPrintable(dir.filePath(u"history.log.1.gz"_s)), "wb");
        gzputs(gz, "Start-Date: 2026-11-01  09:00:00\nInstall: antigo:amd64 (1)\nEnd-Date: 2026-11-01  09:00:01\n");
        gzclose(gz);
        const QList<AptEntry> h = AptHistory::read(10, dir.path());
        QCOMPARE(h.size(), 3);
        QVERIFY(h[0].packageKit());
        QVERIFY(!h[0].error.isEmpty());         // bloco sem End-Date também aparece
        QCOMPARE(h[0].installed.first().to, u"6.12.9-1"_s);
        QCOMPARE(h[0].removed.first().name, u"velho"_s);
        QCOMPARE(h[1].upgraded.size(), 2);
        QCOMPARE(h[1].upgraded.last().from, u"2.41-1"_s);
        QCOMPARE(h[1].upgraded.last().to, u"2.41-2"_s);
        QCOMPARE(h[2].installed.first().name, u"antigo"_s);
        QCOMPARE(AptHistory::read(1, dir.path()).size(), 1);
    }
    void kernels()
    {
        QVERIFY(Reboot::compareVersions(u"6.12.10"_s, u"6.12.9"_s) > 0);
        QVERIFY(Reboot::compareVersions(u"1.0~rc1"_s, u"1.0"_s) < 0);
        QCOMPARE(Reboot::compareVersions(u"1.01"_s, u"1.1"_s), 0);
        const QString run = u"6.12.43+deb13-amd64"_s;
        QCOMPARE(Reboot::newerKernel(run, {run, u"6.12.41+deb13-amd64"_s}), QString());
        QCOMPARE(Reboot::newerKernel(run, {run, u"6.12.48+deb13-amd64"_s, u"6.12.57+deb13-amd64"_s}), u"6.12.57+deb13-amd64"_s);
        QCOMPARE(Reboot::newerKernel(run, {run, u"6.12.57+deb13-cloud-amd64"_s, u"6.12.57+deb13-rt-amd64"_s}), QString());
        QVERIFY(Reboot::compareVersions(u"1:1.0"_s, u"2.0"_s) > 0);
        // Correção do Debian que mantém o nome do núcleo: a versão do pacote em uso vem de /proc/version
        QCOMPARE(Reboot::runningBuild(u"Linux version 6.12.43+deb13-amd64 (debian-kernel@lists.debian.org) (x86_64-linux-gnu-gcc-14 (Debian 14.2.0-19) 14.2.0, "
                                      "GNU ld (GNU Binutils for Debian) 2.44) #1 SMP PREEMPT_DYNAMIC Debian 6.12.43-1 (2025-08-27)"_s), u"6.12.43-1"_s);
        QVERIFY(Reboot::runningBuild(u"Linux version 6.18 (gcc) #1 SMP"_s).isEmpty());
        QCOMPARE(Reboot::newerKernel(u"6.14.0-27-generic"_s, {u"6.14.0-29-generic"_s}), u"6.14.0-29-generic"_s);
    }
    void rebootFile()
    {
        QTemporaryDir dir;
        QVERIFY(!Reboot::check(dir.path()).needed);
        QVERIFY(QDir(dir.path()).mkpath(u"run"_s));
        QFile f(dir.filePath(u"run/reboot-required"_s));
        QVERIFY(f.open(QIODevice::WriteOnly));
        QVERIFY(Reboot::check(dir.path()).needed);
    }
    void noRecoveryYet() { QVERIFY(!createRecoveryProvider()); }

    // ---------- Rede ----------
    void security()
    {
        QCOMPARE(Network::securityOf(0, 0, 0), u"open"_s);
        QCOMPARE(Network::securityOf(1, 0, 0), u"wep"_s);
        QCOMPARE(Network::securityOf(1, 0, 0x188), u"psk"_s);
        QCOMPARE(Network::securityOf(1, 0, 0x588), u"psk"_s);       // WPA2 e WPA3 juntos
        QCOMPARE(Network::securityOf(1, 0, 0x488), u"sae"_s);
        QCOMPARE(Network::securityOf(1, 0, 0x288), u"enterprise"_s);
        QCOMPARE(Network::securityOf(0, 0, 0x888), u"owe"_s);
    }
    void dns()
    {
        QStringList v4, v6;
        QVERIFY(Network::parseServers(u"9.9.9.9, 2620:fe::fe;149.112.112.112"_s, v4, v6));
        QCOMPARE(v4, (QStringList{u"9.9.9.9"_s, u"149.112.112.112"_s}));
        QCOMPARE(v6, QStringList{u"2620:fe::fe"_s});
        for (const QString &bad : {u"9.9"_s, u"quad9.net"_s, u"9.9.9.999"_s, u"fe80::1%eth0"_s, u" , "_s, u"9.9.9.9/24"_s}) {
            QStringList a, b;
            QVERIFY2(!Network::parseServers(bad, a, b), qPrintable(bad));
        }
        NMSettings s{{u"ipv4"_s, {{u"method"_s, u"manual"_s}, {u"dns"_s, 1}, {u"dns-data"_s, QStringList{u"1.1.1.1"_s}}}}, {u"connection"_s, {{u"id"_s, u"casa"_s}}}};
        Network::applyDns(s, {u"9.9.9.9"_s}, {});
        QCOMPARE(s[u"ipv4"_s].value(u"dns-data"_s).toStringList(), QStringList{u"9.9.9.9"_s});
        QVERIFY(!s[u"ipv4"_s].contains(u"dns"_s));
        QVERIFY(s[u"ipv6"_s].value(u"ignore-auto-dns"_s).toBool());
        QCOMPARE(s[u"ipv4"_s].value(u"method"_s).toString(), u"manual"_s);
        QCOMPARE(s[u"connection"_s].value(u"id"_s).toString(), u"casa"_s);
        NMSettings off{{u"ipv6"_s, {{u"method"_s, u"disabled"_s}}}};
        Network::applyDns(off, {u"9.9.9.9"_s}, {u"2620:fe::fe"_s});
        QVERIFY(!off[u"ipv6"_s].contains(u"dns-data"_s) && off[u"ipv4"_s].contains(u"dns-data"_s));
        Network::applyDns(s, {}, {});
        QVERIFY(!s[u"ipv4"_s].contains(u"dns-data"_s) && !s[u"ipv4"_s].value(u"ignore-auto-dns"_s).toBool());
    }

    // ---------- Tela ----------
    void screens()
    {
        const QByteArray json = "aviso qualquer\n{\"outputs\":["
            "{\"id\":2,\"name\":\"HDMI-A-1\",\"connected\":true,\"enabled\":true,\"priority\":2,\"rotation\":1,\"scale\":1,\"pos\":{\"x\":1366,\"y\":0},\"currentModeId\":\"7\","
            "\"modes\":[{\"id\":\"7\",\"size\":{\"width\":1920,\"height\":1080},\"refreshRate\":60}]},"
            "{\"id\":1,\"name\":\"eDP-1\",\"connected\":true,\"enabled\":true,\"priority\":1,\"rotation\":1,\"scale\":1,\"pos\":{\"x\":0,\"y\":0},\"currentModeId\":\"1\","
            "\"modes\":[{\"id\":\"1\",\"size\":{\"width\":1366,\"height\":768},\"refreshRate\":59.9}]},"
            "{\"id\":3,\"name\":\"DP-1\",\"connected\":false,\"enabled\":false}]}";
        QList<Screens::Output> o = Screens::parse(json);
        QCOMPARE(o.size(), 2);
        QCOMPARE(o[0].name, u"eDP-1"_s);
        QCOMPARE(Screens::sideOf(o[1], o[0]), u"right"_s);
        o[0].scale = 2;                                     // a principal encolhe: a outra encosta de novo
        Screens::place(o, u"right"_s);
        QCOMPARE(o[1].pos, QPoint(683, 0));
        Screens::place(o, u"left"_s);
        QCOMPARE(o[1].pos, QPoint(0, 0));
        QCOMPARE(o[0].pos, QPoint(1920, 0));
        o[1].rotation = 2;
        Screens::place(o, u"above"_s);
        QCOMPARE(o[0].pos, QPoint(0, 1920));
        o[1].enabled = false;
        const QStringList args = Screens::arguments(o);
        QVERIFY(args.contains(u"output.1.scale.2"_s) && args.contains(u"output.1.position.0,1920"_s));
        QVERIFY(args.contains(u"output.2.disable"_s) && !args.contains(u"output.2.mode.7"_s));
        QVERIFY(Screens::parse("lixo").isEmpty());
    }

    // ---------- Contas ----------
    void userNames()
    {
        QVERIFY(Users::nameError(u"zezinho-1"_s).isEmpty());
        for (const QString &bad : {u""_s, u"Ana"_s, u"1ana"_s, u"jo\u00e3o"_s, u"a b"_s, u"-x"_s, u"a:b"_s, u"root"_s, u"a\n"_s, QString(33, u'a')})
            QVERIFY2(!Users::nameError(bad).isEmpty(), qPrintable(bad));
    }
    void passwords()
    {
        QVERIFY(!Users::passwordError(u"12345"_s, u"12345"_s).isEmpty());
        QVERIFY(!Users::passwordError(u"123456"_s, u"123457"_s).isEmpty());
        QVERIFY(Users::passwordError(u"123456"_s, u"123456"_s).isEmpty());
        const QString a = Users::hashPassword(u"segredo é"_s), b = Users::hashPassword(u"segredo é"_s);
        QVERIFY(a.startsWith(u'$') && a != b && !a.contains("segredo"_L1));
        crypt_data d{};
        QCOMPARE(QString::fromLatin1(crypt_r("segredo é", qPrintable(a), &d)), a);
    }

    // ---------- Outros ----------
    void locales()
    {
        QCOMPARE(Region::parseLocales("C\nC.utf8\nPOSIX\nen_US\npt_BR.utf8\npt_BR.UTF-8\nca_ES.utf8@valencia\n"),
                 (QStringList{u"pt_BR.UTF-8"_s, u"ca_ES.UTF-8@valencia"_s}));
        QVERIFY(Region::localeText(u"pt_BR.UTF-8"_s).startsWith(u"Portugu\u00eas"_s));
    }
    void dates()
    {
        QCOMPARE(System::parseDateTime(u"25/12/2026"_s, u"14:30"_s), QDateTime(QDate(2026, 12, 25), QTime(14, 30)));
        QVERIFY(!System::parseDateTime(u"31/02/2026"_s, u"10:00"_s).isValid());
        QVERIFY(!System::parseDateTime(u"25/12/1999"_s, u"10:00"_s).isValid());
        QVERIFY(!System::parseDateTime(u"25/12/2026"_s, u"25:00"_s).isValid());
    }
    void layouts()
    {
        QTemporaryDir dir;
        QFile f(dir.filePath(u"evdev.xml"_s));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("<xkbConfigRegistry><modelList><model><configItem><name>pc104</name><description>x</description></configItem></model></modelList><layoutList>"
                "<layout><configItem><name>br</name><description>Portuguese (Brazil)</description></configItem><variantList>"
                "<variant><configItem><name>thinkpad</name><description>ThinkPad</description></configItem></variant></variantList></layout>"
                "<layout><configItem><name>us</name><description>English (US)</description></configItem></layout></layoutList></xkbConfigRegistry>");
        f.close();
        const auto l = Input::parseLayouts(f.fileName());
        QCOMPARE(l.size(), 3);
        QCOMPARE(l[1].first, u"br|thinkpad"_s);
        QCOMPARE(l[2].first, u"us|"_s);
    }
};

QTEST_GUILESS_MAIN(TestPConfig)
#include "tst_pconfig.moc"
