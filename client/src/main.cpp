#include "main_window.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QDateTime>
#include <QDir>
#include <QFile>

int main(int argc,char **argv) {
    QApplication app(argc,argv);
    QApplication::setApplicationName("RMTerminal"); QApplication::setApplicationVersion("0.1.0");
    QCommandLineParser parser; parser.setApplicationDescription("Windows native six-axis terminal - local simulation P1");
    parser.addHelpOption(); parser.addVersionOption();
    parser.addOptions({
        {{"p","port"},"Loopback MQTT simulator port","port","3333"},
        {"log","JSONL output path","path",QDir::currentPath()+"/logs/client-"+QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss")+".jsonl"},
        {"connect","Connect to local simulator on startup"},
        {"self-test","Run test trajectory, request enable once, then exit (seconds)","seconds"},
        {"screenshot","Save window screenshot near test completion","path"},
        {"freeze-at-ms","Pause test input for 700 ms","ms","0"}
    });
    parser.process(app);
    bool ok=false; const int port=parser.value("port").toInt(&ok);
    if(!ok||port<1024||port>65535) return 2;
    int seconds=0;
    if(parser.isSet("self-test")) { seconds=parser.value("self-test").toInt(&ok); if(!ok||seconds<3||seconds>3600)return 2; }
    MainWindow window(port,parser.value("log")); window.show();
    if(seconds) window.runAutomated(seconds,parser.value("screenshot"),parser.value("freeze-at-ms").toInt());
    else if(parser.isSet("connect")) window.startConnection();
    return app.exec();
}
