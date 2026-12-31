#include <QApplication>
#include <QDebug>
#include <QIcon>
#include <QLocale>
#include <QSettings>
#include <QTranslator>
#include <QDialog>
#include <QKeyEvent>
#include <QLibraryInfo>
#include <QLocale>

#include "MainWindow.h"

class EscapeDialogFilter : public QObject
{
protected:
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if (event->type() == QEvent::KeyPress)
        {
            QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
            if (keyEvent->key() == Qt::Key_Escape)
            {
                QWidget *activeWin = QApplication::activeWindow();
                QDialog *dlg = qobject_cast<QDialog *>(activeWin);
                if (dlg)
                {
                    dlg->close();
                    return true;
                }
            }
        }
        return QObject::eventFilter(obj, event);
    }
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setWindowIcon(QIcon(":/appicon.svg"));

    QSettings settings("LinuxFileCommander", "MainWindow");
    QString lang = settings.value("language", "auto").toString();

    if (lang == "auto")
    {
        QString sysName = QLocale::system().name();
        if (sysName.startsWith("zh"))
        {
            lang = "zh_CN";
        }
        else
        {
            lang = sysName.left(2);
        }
    }

    /*
    static QTranslator qtTranslator;
    if (qtTranslator.load(QLocale(langCode), "qtbase", "_",
                          QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
    {
        app.installTranslator(&qtTranslator);
    }
    */

    QTranslator translator;
    QString qmPath = QString(":/i18n/lfc_%1.qm").arg(lang);
    if (translator.load(qmPath))
    {
        app.installTranslator(&translator);
        static QTranslator qtTranslator;
        if (qtTranslator.load(QLocale(lang), "qtbase", "_",
                              QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        {
            app.installTranslator(&qtTranslator);
        }

        // if (lang == "he")
        //{
        //    app.setLayoutDirection(Qt::RightToLeft);
        //}
    }
    else
    {
        qWarning() << "Konnte Sprachdatei nicht laden:" << qmPath;
    }

    MainWindow window;
    window.show();
    window.raise();
    window.activateWindow();

    return app.exec();
}
