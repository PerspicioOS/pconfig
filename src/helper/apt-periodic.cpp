// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
//
// Executado como administrador pelo pkexec, só depois da autorização do Polkit. Faz uma única coisa:
// grava de quantos em quantos dias o APT consulta os repositórios. Aceita apenas 0, 1 ou 7, não lê
// nada do ambiente e não aceita caminhos.
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

static constexpr char kDir[] = "/etc/apt/apt.conf.d";
static constexpr char kFile[] = "90pconfig";            // lido depois do 20auto-upgrades, que é preservado
static constexpr char kTemp[] = ".90pconfig.new";       // o APT ignora nomes que começam com ponto

static int fail(const char *what)
{
    std::fprintf(stderr, "pconfig: %s: %s\n", what, std::strerror(errno));
    return 1;
}

int main(int argc, char *argv[])
{
    if (argc != 2 || std::strlen(argv[1]) != 1 || !std::strchr("017", argv[1][0])) {
        std::fputs("uso: apt-periodic 0|1|7\n", stderr);
        return 2;
    }
    if (::geteuid() != 0) {
        std::fputs("pconfig: precisa ser executado pelo pkexec\n", stderr);
        return 1;
    }
    const std::string text = std::string("// Gravado pelo PConfig (Atualizações > Verificação automática).\n"
                                         "// Apague este arquivo para voltar ao padrão do sistema.\n"
                                         "APT::Periodic::Update-Package-Lists \"") + argv[1] + "\";\n";
    const int dir = ::open(kDir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dir < 0)
        return fail(kDir);
    ::unlinkat(dir, kTemp, 0);
    const int fd = ::openat(dir, kTemp, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (fd < 0)
        return fail(kTemp);
    const bool written = ::write(fd, text.data(), text.size()) == ssize_t(text.size()) && ::fchmod(fd, 0644) == 0 && ::fsync(fd) == 0;
    ::close(fd);
    if (!written || ::renameat(dir, kTemp, dir, kFile) != 0) {
        const int e = errno;
        ::unlinkat(dir, kTemp, 0);
        errno = e;
        return fail(kFile);
    }
    ::fsync(dir);
    return 0;
}
