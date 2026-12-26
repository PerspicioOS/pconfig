// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "classify.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <zlib.h>

using namespace Qt::StringLiterals;

QString Classify::area(const QString &name)
{
    static const QRegularExpression kernel(u"^linux-(image|headers|modules|kbuild|compiler|support|base|binary|generic|libc-dev)(-|\\z)"_s);
    static const QRegularExpression driver(
        u"^(firmware-|linux-firmware|bluez-firmware|intel-microcode|amd64-microcode|nvidia-|libnvidia-|xserver-xorg-video-|"
        "mesa-(va|vdpau|vulkan|opencl|libgallium)|libgl1-mesa-dri|broadcom-sta-|printer-driver-|"
        "intel-media-va-driver|i965-va-driver)|-dkms\\z"_s);
    return kernel.match(name).hasMatch() ? u"kernel"_s : driver.match(name).hasMatch() ? u"driver"_s : u"system"_s;
}

bool Classify::needsRestart(const QString &package)
{
    const QString name = package.section(u':', 0, 0);
    // O compositor e a shell continuam em uso até a próxima sessão. Inclui o
    // backport distribuído pelo Perspicio, mesmo quando vem como dependência.
    static const QSet<QString> desktop = {
        u"perspicio-kwin-fix"_s, u"perspicio-shell"_s,
        u"kwin"_s, u"kwin-common"_s, u"kwin-data"_s, u"kwin-wayland"_s,
        u"kwin-x11"_s, u"libkwin6"_s, u"plasma-workspace"_s
    };
    if (desktop.contains(name))
        return true;
    const QString kind = area(name);
    return kind == "kernel"_L1 ? !name.startsWith("linux-libc-dev"_L1) && !name.startsWith("linux-headers"_L1)
                               : kind == "driver"_L1 && !name.startsWith("printer-driver-"_L1);
}

Classify::Policy Classify::readPolicy(const QString &policy)
{
    // sed:
    //   Candidate: 4.9-2+deb13u1
    //   Version table:
    //      4.9-2+deb13u1 500
    //         500 http://security.debian.org/debian-security trixie-security/main amd64 Packages
    //  *** 4.9-2 500                      <- a instalada
    Policy out;
    QString package, candidate;
    bool pending = false;    // entre a candidata e a instalada
    for (const QString &line : policy.split(u'\n')) {
        if (line.isEmpty())
            continue;
        if (!line.at(0).isSpace()) {
            package = line.endsWith(u':') ? line.chopped(1) : QString();
            candidate.clear();
            pending = false;
        } else if (line.startsWith("  Candidate: "_L1)) {
            candidate = line.mid(13).trimmed();
        } else if (line.startsWith(" *** "_L1)) {
            // Só conta se a candidata veio acima da instalada
            if (pending)
                out.pending.insert(package);
            pending = false;
        } else if (line.startsWith("     "_L1) && line.size() > 5 && !line.at(5).isSpace()) {
            // Acima da candidata podem existir versões que o sistema não vai instalar
            if (!pending && !package.isEmpty() && line.trimmed().section(u' ', 0, 0) == candidate)
                pending = true;
        } else if (pending && !package.isEmpty()) {
            // prioridade endereço conjunto/seção arquitetura Packages
            const QString suite = line.simplified().section(u' ', 2, 2).section(u'/', 0, 0);
            if (suite.endsWith("-security"_L1))
                out.security.insert(package);
        }
    }
    return out;
}

// Pacotes de componentes "desktop-application" ou "web-application" de um catálogo DEP-11 (YAML), lido
// linha a linha: carregar o documento todo custaria dezenas de MB
static void readCatalog(const QString &path, const QSet<QString> &wanted, QSet<QString> &found)
{
    const gzFile file = ::gzopen(QFile::encodeName(path).constData(), "rb");
    if (!file)
        return;
    char buffer[8192];
    bool app = false, lineStart = true;
    QString package;
    const auto finish = [&] {
        if (app && wanted.contains(package))
            found.insert(package);
        app = false;
        package.clear();
    };
    while (::gzgets(file, buffer, sizeof buffer)) {
        const QByteArrayView line(buffer);
        const bool whole = line.endsWith('\n');
        if (lineStart) {
            if (line.startsWith("---"))
                finish();
            else if (line.startsWith("Type: "))
                app = line.contains("desktop-app") || line.contains("web-app");
            else if (line.startsWith("Package: "))
                package = QString::fromUtf8(line.sliced(9).trimmed());
        }
        lineStart = whole;
    }
    finish();
    ::gzclose(file);
}

QSet<QString> Classify::applications(const QStringList &names, const QString &root)
{
    QSet<QString> candidates, found;
    const QDir info(root + u"/var/lib/dpkg/info"_s);
    for (const QString &name : names) {
        // Pacotes com várias arquiteturas: "nome:arch.list"
        for (const QString &list : info.entryList({name + u".list"_s, name + u":*.list"_s}, QDir::Files)) {
            QFile f(info.filePath(list));
            if (f.open(QIODevice::ReadOnly) && f.readAll().contains("/usr/share/applications/"))
                candidates.insert(name);
        }
    }
    if (candidates.isEmpty())
        return found;               // o caso comum: nem abre os catálogos
    const QDir catalogs(root + u"/var/lib/swcatalog/yaml"_s);
    for (const QString &file : catalogs.entryList({u"*.yml.gz"_s, u"*.yml"_s}, QDir::Files))
        if (found.size() < candidates.size())
            readCatalog(catalogs.filePath(file), candidates, found);
    return found;
}
