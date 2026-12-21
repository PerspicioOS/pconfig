// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTextStream>
#include <QTimer>
#include <QTranslator>

#include <malloc.h>
#include <unistd.h>

#include "app/app.h"
#include "app/glyphprovider.h"
#include "app/instance.h"

using namespace Qt::StringLiterals;

Q_IMPORT_QML_PLUGIN(PConfigPlugin)

static const QStringList kPages = {u"system"_s, u"appearance"_s, u"network"_s, u"bluetooth"_s, u"sound"_s, u"display"_s, u"input"_s,
                                   u"power"_s, u"apps"_s, u"privacy"_s, u"users"_s, u"region"_s, u"updates"_s, u"about"_s};

// Devolve -1 para abrir a janela em "page"
static int commandLine(int argc, char *argv[], QString &page)
{
    // --help e --version funcionam sem tela
    QCoreApplication core(argc, argv);
    core.setApplicationName(u"pconfig"_s);
    core.setApplicationVersion(QStringLiteral(PCONFIG_VERSION));
    QCommandLineParser parser;
    parser.setApplicationDescription(u"PConfig - configurações, manutenção e atualizações do Perspicio OS\n\n"
                                     "Seções: "_s + kPages.join(u", "_s));
    const QCommandLineOption help({u"h"_s, u"help"_s}, u"Mostra esta ajuda e sai."_s);
    const QCommandLineOption version({u"v"_s, u"version"_s}, u"Mostra a versão e sai."_s);
    parser.addOptions({help, version});
    parser.addPositionalArgument(u"seção"_s, u"Seção que deve ser aberta."_s, u"[seção]"_s);
    QTextStream out(stdout), err(stderr);
    if (!parser.parse(core.arguments())) {
        err << "pconfig: " << parser.errorText() << "\nUse pconfig --help para ver as opções.\n";
        return 2;
    }
    if (parser.isSet(help)) {
        out << parser.helpText();
        return 0;
    }
    if (parser.isSet(version)) {
        out << "pconfig " PCONFIG_VERSION "\n";
        return 0;
    }
    const QStringList pages = parser.positionalArguments();
    if (pages.size() > 1 || !kPages.contains(pages.value(0))) {
        err << "pconfig: seção desconhecida: " << pages.join(u' ') << "\nUse pconfig --help para ver as seções.\n";
        return 2;
    }
    page = pages.first();
    return -1;
}

static void preferEnv(const char *name, const char *value)
{
    if (!qEnvironmentVariableIsSet(name))
        qputenv(name, value);
}

int main(int argc, char *argv[])
{
    QString page;
    if (argc > 1)
        if (const int code = commandLine(argc, argv, page); code >= 0)
            return code;
    if (::geteuid() == 0) {
        QTextStream(stderr) << "O PConfig não deve ser aberto como administrador (root). A senha é pedida só quando for necessária.\n";
        return 1;
    }

    // Mesmas escolhas do Pulse: desenho pelo processador, sem carregar o driver de vídeo, porque a
    // tela só muda quando a pessoa mexe. Precisa vir antes do QGuiApplication.
    ::mallopt(M_TRIM_THRESHOLD, 128 * 1024);
    ::mallopt(M_MMAP_THRESHOLD, 128 * 1024);
    QQuickWindow::setSceneGraphBackend(u"software"_s);
    preferEnv("QT_WAYLAND_DISABLE_HW_INTEGRATION", "1");
    preferEnv("QV4_FORCE_INTERPRETER", "1");

    argc = 1;       // a seção já foi lida
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"PConfig"_s);
    app.setOrganizationName(u"Perspicio"_s);
    app.setApplicationDisplayName(App::displayName());
    app.setApplicationVersion(QStringLiteral(PCONFIG_VERSION));
    QGuiApplication::setDesktopFileName(u"pconfig"_s);
    QQuickStyle::setStyle(u"Basic"_s);

    // Uma janela só: abrir de novo leva a que já existe para a seção pedida
    Instance instance;
    if (!instance.claim()) {
        instance.forward(page);
        return 0;
    }

    App pconfig(nullptr);
    pconfig.setStartPage(page);
    QQmlApplicationEngine engine;
    engine.addImageProvider(u"glyph"_s, new GlyphProvider);
    engine.addImageProvider(u"avatar"_s, new AvatarProvider);
    engine.loadFromModule("PConfig", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QObject::connect(&instance, &Instance::openRequested, window, [&pconfig, window](const QString &wanted, const QString &token) {
        if (!token.isEmpty())
            qputenv("XDG_ACTIVATION_TOKEN", token.toUtf8());        // permissão do Wayland para vir à frente
        if (window->visibility() == QWindow::Minimized)
            window->showNormal();
        window->raise();
        window->requestActivate();
        if (!wanted.isEmpty())
            emit pconfig.pageRequested(wanted);
    });
    QObject::connect(window, &QQuickWindow::frameSwapped, &app, [&engine] {
        if (qEnvironmentVariableIsSet("PCONFIG_BENCH")) {
            timespec t;
            ::clock_gettime(CLOCK_MONOTONIC, &t);
            QTextStream(stderr) << "FRAME " << t.tv_sec * 1000 + t.tv_nsec / 1000000 << Qt::endl;
        }
        // Devolve ao sistema o que só foi usado para abrir
        QTimer::singleShot(1500, qApp, [&engine] {
            engine.trimComponentCache();
            ::malloc_trim(0);
        });
    }, Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
    return app.exec();
}
