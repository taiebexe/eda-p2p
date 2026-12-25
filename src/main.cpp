#include "ChatController.h"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>

namespace {
bool parsePort(const QString& text, quint16& port)
{
    bool ok = false;
    const uint value = text.toUInt(&ok);
    if (!ok || value > 65535)
        return false;
    port = static_cast<quint16>(value);
    return true;
}
} // namespace

int main(int argc, char* argv[])
{
    // Kompakte Desktop-Variante des Material-Stils (muss vor QGuiApplication stehen).
    qputenv("QT_QUICK_CONTROLS_MATERIAL_VARIANT", "Dense");

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName("EDA P2P");
    QGuiApplication::setApplicationVersion("0.2");
    // Legen den Speicherort für QSettings (ProfileStore) und den Verlauf (HistoryStore) fest.
    QGuiApplication::setOrganizationName("TH Koeln");
    QGuiApplication::setOrganizationDomain("th-koeln.de");

    QCommandLineParser parser;
    parser.setApplicationDescription("LAN-Chat per UDP-Broadcast und TCP-Direktverbindung");
    parser.addHelpOption();
    parser.addVersionOption();

    const QCommandLineOption nameOpt({"n", "name"}, "Anzeigename beim ersten Start", "name",
                                     qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME")));
    const QCommandLineOption udpOpt({"u", "udp-port"}, "UDP-Port für Broadcasts (für alle gleich)",
                                    "port", "45454");
    const QCommandLineOption tcpOpt({"t", "tcp-port"}, "TCP-Port für DMs (0 = automatisch)",
                                    "port", "45455");
    parser.addOptions({nameOpt, udpOpt, tcpOpt});
    parser.process(app);

    quint16 udpPort = 0;
    quint16 tcpPort = 0;
    if (!parsePort(parser.value(udpOpt), udpPort) || udpPort == 0
        || !parsePort(parser.value(tcpOpt), tcpPort)) {
        qCritical("Ungültiger Port. Erlaubt: 1-65535 (TCP auch 0).");
        return 1;
    }

    // Controller VOR der Engine erzeugen -> wird NACH QML zerstört (kein Zugriff auf totes Objekt).
    ChatController controller(parser.value(nameOpt), udpPort, tcpPort);
    controller.start();

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.setInitialProperties({{"controller", QVariant::fromValue(&controller)}});
    engine.loadFromModule("EdaP2P", "Main");

    return QGuiApplication::exec();
}
