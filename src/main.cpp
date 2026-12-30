// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTextStream>
#include <QTimer>

#include <malloc.h>
#include <unistd.h>

#include "app/glyphprovider.h"
#include "app/monitor.h"
#include "app/settings.h"

using namespace Qt::StringLiterals;

Q_IMPORT_QML_PLUGIN(PulsePlugin)

// Devolve o código de saída; -1 = abrir a janela, com o processo pedido em *pid
static int commandLine(int argc, char *argv[], int *pid)
{
    // --help e --version funcionam sem tela
    QCoreApplication core(argc, argv);
    core.setApplicationName(u"pulse"_s);
    core.setApplicationVersion(QStringLiteral(PULSE_VERSION));
    QCommandLineParser parser;
    parser.setApplicationDescription(u"Pulse - monitor de sistema do Perspicio OS\n"
                                     "CPU, memória, disco, rede e processos. Funciona sem internet."_s);
    const QCommandLineOption help({u"h"_s, u"help"_s}, u"Mostra esta ajuda e sai."_s);
    const QCommandLineOption version({u"v"_s, u"version"_s}, u"Mostra a versão e sai."_s);
    const QCommandLineOption process(u"process"_s, u"Abre em Processos, com este processo selecionado."_s, u"PID"_s);
    parser.addOptions({help, version, process});
    if (!parser.parse(core.arguments()) || !parser.positionalArguments().isEmpty()) {
        const QString what = parser.positionalArguments().isEmpty() ? parser.errorText()
            : u"argumento desconhecido: "_s + parser.positionalArguments().constFirst();
        QTextStream(stderr) << "pulse: " << what << "\nUse pulse --help para ver as opções.\n";
        return 2;
    }
    if (parser.isSet(help))
        QTextStream(stdout) << parser.helpText();
    else if (parser.isSet(version))
        QTextStream(stdout) << "pulse " PULSE_VERSION "\n";
    else if (parser.isSet(process)) {
        bool number = false;
        *pid = parser.value(process).toInt(&number);
        if (!number || *pid <= 0) {
            QTextStream(stderr) << "pulse: PID inválido: " << parser.value(process) << "\n";
            return 2;
        }
        return -1;
    }
    return 0;
}

static void preferEnv(const char *name, const char *value)
{
    if (!qEnvironmentVariableIsSet(name))
        qputenv(name, value);
}

int main(int argc, char *argv[])
{
    int pid = 0;
    if (argc > 1 && !(argc == 3 && QByteArrayView(argv[1]) == "-platform")) {
        const int code = commandLine(argc, argv, &pid);
        if (code >= 0)
            return code;
    }
    if (::geteuid() == 0) {
        QTextStream(stderr) << "O Pulse não deve ser aberto como administrador (root).\n";
        return 1;
    }

    // Uma única área de alocação para as duas threads, e memória livre devolvida ao sistema
    ::mallopt(M_ARENA_MAX, 1);
    ::mallopt(M_TRIM_THRESHOLD, 128 * 1024);
    ::mallopt(M_MMAP_THRESHOLD, 128 * 1024);

    // Desenho pelo processador: a tela muda pouco (uma vez por segundo, só nas partes alteradas),
    // e assim o driver de vídeo, que sozinho passaria da meta de memória, não é carregado.
    // Precisa vir antes do QGuiApplication: sem um valor definido, o tema do Plasma cria um
    // contexto OpenGL de teste ao iniciar, e isso carrega o driver inteiro (cerca de 60 MB).
    QQuickWindow::setSceneGraphBackend(u"software"_s);
    preferEnv("QT_WAYLAND_DISABLE_HW_INTEGRATION", "1");
    // O QML daqui é leve: gerar código de máquina para ele custa mais memória do que economiza
    preferEnv("QV4_FORCE_INTERPRETER", "1");

    QGuiApplication app(argc, argv);
    app.setApplicationName(u"Pulse"_s);
    app.setOrganizationName(u"Perspicio"_s);
    app.setApplicationDisplayName(u"Pulse"_s);
    app.setApplicationVersion(QStringLiteral(PULSE_VERSION));
    QGuiApplication::setDesktopFileName(u"pulse"_s);   // o ícone da janela vem do pulse.desktop
    QQuickStyle::setStyle(u"Basic"_s);

    Settings settings(nullptr);
    Monitor monitor(nullptr);
    const QString bench = qEnvironmentVariable("PULSE_BENCH");   // seção a medir (tests/bench.sh)
    if (!bench.isEmpty())
        monitor.setPage(bench);
    if (pid > 0) {
        monitor.setPage(u"processes"_s);
        monitor.processes()->show(pid);
    }

    QQmlApplicationEngine engine;
    engine.addImageProvider(u"glyph"_s, new GlyphProvider);
    engine.loadFromModule("Pulse", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    monitor.setWindow(window);

    QObject::connect(window, &QQuickWindow::frameSwapped, &app, [bench, &engine] {
        if (!bench.isEmpty())
            QTextStream(stderr) << "FRAME " << monotonicMs() << Qt::endl;
        // Devolve o que só foi usado para abrir
        QTimer::singleShot(1500, qApp, [&engine] {
            engine.trimComponentCache();
            ::malloc_trim(0);
        });
    }, Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));

    return app.exec();
}
