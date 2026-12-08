#include <QCoreApplication>
#include <QLocalSocket>
#include <QTextStream>

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);

    if (argc < 2) {
        QTextStream(stderr) << "Usage: librepods-ctl <command>\n"
                            << "Commands:\n"
                            << "  noise:off           Disable noise control\n"
                            << "  noise:anc           Enable Active Noise Cancellation\n"
                            << "  noise:transparency  Enable Transparency mode\n"
                            << "  noise:adaptive      Enable Adaptive mode\n"
                            << "  ca:on               Enable Conversational Awareness\n"
                            << "  ca:off              Disable Conversational Awareness\n"
                            << "  takeover            Switch AirPods audio to this PC\n"
                            << "  reverse             Reclaim AirPods audio after reverse switch\n"
                            << "  popup               Show the AirPods battery/case popup\n"
                            << "  cap:<75-100>        Set Loud Sound Cap (PPE Cap Level) in dB\n"
                            << "  status              Print one-line status for status bars/panels\n"
                            << "  status:json         Print JSON status (Waybar/Polybar/GenMon)\n";
        return 1;
    }

    QLocalSocket socket;
    socket.connectToServer("app_server");

    if (!socket.waitForConnected(500)) {
        QTextStream(stderr) << "Could not connect to librepods (is it running?)\n";
        return 1;
    }

    const QByteArray cmd(argv[1]);
    socket.write(cmd);
    socket.flush();
    socket.waitForBytesWritten(200);

    if (cmd == "status" || cmd == "status:json") {
        if (socket.waitForReadyRead(500)) {
            QTextStream(stdout) << QString::fromUtf8(socket.readAll());
        }
    }

    socket.disconnectFromServer();
    return 0;
}
