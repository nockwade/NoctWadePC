#include <QCoreApplication>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSslSocket>
#include <QTimer>
int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    qInfo()<<QSslSocket::activeBackend()<<QSslSocket::supportsSsl();
    if(QSslSocket::activeBackend()!="schannel" || !QSslSocket::supportsSsl()) return 2;
    QNetworkAccessManager net;
    auto *reply=net.get(QNetworkRequest(QUrl("https://github.com/nockwade/NoctWadePC")));
    QObject::connect(reply,&QNetworkReply::finished,&app,[&]{
        qInfo()<<reply->error()<<reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
        app.exit(reply->error()==QNetworkReply::NoError ? 0 : 1);
    });
    QTimer::singleShot(20000,&app,[]{QCoreApplication::exit(3);});
    return app.exec();
}
