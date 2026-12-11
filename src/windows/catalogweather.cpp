#include "catalogweather.h"
#include <QDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrlQuery>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <functional>
#include <cmath>

void openWeather(QWidget *parent)
{
    QDialog d(parent);
    d.setWindowTitle(QObject::tr("Погода (Open-Meteo)"));
    QFormLayout form(&d);
    QLineEdit city;
    QPushButton get(QObject::tr("Получить погоду"));
    QLabel status(QObject::tr("Введите город."));
    status.setWordWrap(true);
    form.addRow(QObject::tr("Город"), &city);
    form.addRow(&get);
    form.addRow(&status);
    d.setMinimumWidth(420);
    QNetworkAccessManager manager;
    const auto cache = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
                         .filePath(QStringLiteral("weather-cache.json"));
    const auto weatherText = [&](const QJsonObject &o) {
        const auto w = o.value("current").toObject();
        auto temp=w.value("temperature_2m"), hum=w.value("relative_humidity_2m"), code=w.value("weather_code");
        if (!temp.isDouble() || !hum.isDouble() || !code.isDouble()) return QString();
        const int c=code.toInt(-1);
        QString label=QObject::tr("код %1").arg(c);
        if(c==0) label=QObject::tr("Ясно");
        else if(c<=3 && c>0) label=QObject::tr("Облачно");
        else if(c==45 || c==48) label=QObject::tr("Туман");
        else if(c>=51 && c<=57) label=QObject::tr("Морось");
        else if((c>=61 && c<=67) || (c>=80 && c<=82)) label=QObject::tr("Дождь");
        else if((c>=71 && c<=77) || c==85 || c==86) label=QObject::tr("Снег");
        else if(c>=95) label=QObject::tr("Гроза");
        return QObject::tr("%1 °C, влажность %2%. %3.").arg(temp.toDouble()).arg(hum.toDouble()).arg(label);
    };
    const auto fail=[&](const QString &search,const QString &error) {
        get.setEnabled(true);
        QFile f(cache);
        if(f.open(QIODevice::ReadOnly)) {
            const auto o=QJsonDocument::fromJson(f.readAll()).object();
            const auto w=weatherText(o.value("data").toObject());
            const auto at=QDateTime::fromString(o.value("savedAt").toString(),Qt::ISODate);
            if(o.value("city").toString().compare(search,Qt::CaseInsensitive)==0 && !w.isEmpty() && at.isValid()) {
                const auto age=qMax<qint64>(0,at.secsTo(QDateTime::currentDateTimeUtc()));
                status.setText(QObject::tr("%1\n%2, возраст %3 мин: %4").arg(error, age > 3600 ? QObject::tr("Просроченный кэш") : QObject::tr("Кэш")).arg(age/60).arg(w));
                return;
            }
        }
        status.setText(error);
    };
    const auto request=[&](const QUrl &url,const QString &search,std::function<void(QJsonObject)> consume) {
        QNetworkRequest req(url);
        req.setTransferTimeout(8000);
        auto *reply=manager.get(req);
        QObject::connect(reply,&QNetworkReply::finished,&d,[&,reply,search,consume] {
            const auto data=reply->readAll();
            const auto err=reply->error();
            const auto errText=reply->errorString();
            reply->deleteLater();
            if(err!=QNetworkReply::NoError) { fail(search,errText); return; }
            QJsonParseError pe;
            const auto doc=QJsonDocument::fromJson(data,&pe);
            if(pe.error!=QJsonParseError::NoError || !doc.isObject()) { fail(search,QObject::tr("Некорректный JSON.")); return; }
            if(doc.object().value("error").toBool()) {
                fail(search,doc.object().value("reason").toString(QObject::tr("Ошибка сервиса."))); return;
            }
            consume(doc.object());
        });
    };
    QObject::connect(&get,&QPushButton::clicked,&d,[&] {
        const auto search=city.text().trimmed();
        if(search.isEmpty()) { status.setText(QObject::tr("Введите город.")); return; }
        QFile f(cache);
        if(f.open(QIODevice::ReadOnly)) {
            const auto o=QJsonDocument::fromJson(f.readAll()).object();
            const auto at=QDateTime::fromString(o.value("savedAt").toString(),Qt::ISODate);
            const auto age=at.secsTo(QDateTime::currentDateTimeUtc());
            const auto w=weatherText(o.value("data").toObject());
            if(o.value("city").toString().compare(search,Qt::CaseInsensitive)==0 && at.isValid() && age>=0 && age<=3600 && !w.isEmpty()) {
                status.setText(QObject::tr("Кэш, возраст %1 мин: %2").arg(age/60).arg(w)); return;
            }
        }
        get.setEnabled(false);
        status.setText(QObject::tr("Ищем координаты города…"));
        QUrl geo(QStringLiteral("https://geocoding-api.open-meteo.com/v1/search"));
        QUrlQuery q;
        q.addQueryItem("name",search); q.addQueryItem("count","1"); q.addQueryItem("language","ru"); q.addQueryItem("format","json");
        geo.setQuery(q);
        request(geo,search,[&,search](const QJsonObject &o) {
            const auto matches=o.value("results").toArray();
            if(matches.isEmpty()) { fail(search,QObject::tr("Город не найден.")); return; }
            const auto place=matches[0].toObject();
            const auto lat=place.value("latitude"), lon=place.value("longitude");
            if(!lat.isDouble()||!lon.isDouble()) { fail(search,QObject::tr("Сервис не вернул координаты.")); return; }
            status.setText(QObject::tr("Получаем текущую погоду…"));
            QUrl url(QStringLiteral("https://api.open-meteo.com/v1/forecast"));
            QUrlQuery args;
            args.addQueryItem("latitude",QString::number(lat.toDouble(),'f',6));
            args.addQueryItem("longitude",QString::number(lon.toDouble(),'f',6));
            args.addQueryItem("current","temperature_2m,relative_humidity_2m,weather_code");
            url.setQuery(args);
            request(url,search,[&,search,place](const QJsonObject &data) {
                const auto w=weatherText(data);
                if(w.isEmpty()) { fail(search,QObject::tr("В ответе нет данных о погоде.")); return; }
                get.setEnabled(true);
                status.setText(QObject::tr("%1: %2").arg(place.value("name").toString(search),w));
                QSaveFile f(cache);
                const auto bytes=QJsonDocument(QJsonObject{{"city",search},{"data",data},
                    {"savedAt",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}}).toJson();
                if(!f.open(QIODevice::WriteOnly) || f.write(bytes)!=bytes.size() || !f.commit())
                    status.setText(status.text()+QObject::tr("\nКэш не сохранён."));
            });
        });
    });
    QObject::connect(&city,&QLineEdit::returnPressed,&get,&QPushButton::click);
    d.exec();
}
