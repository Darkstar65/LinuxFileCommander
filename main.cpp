#include <QApplication>
#include <QDebug>
#include <QIcon>
#include <QLocale>
#include <QSettings>
#include <QTranslator>
#include <QDialog>
#include <QKeyEvent>
#include <QLibraryInfo>
#include <QFile>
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
    QIcon appIcon;
    QIcon rawSvg(":/appicon.svg");
    for (int sz : {16, 24, 32, 48, 64, 128})
    {
        QPixmap pm = rawSvg.pixmap(sz, sz);
        if (!pm.isNull())
        {
            appIcon.addPixmap(pm);
        }
    }

    app.setApplicationName("LinuxFileCommander");
    app.setDesktopFileName("linux-filecommander");
    app.setWindowIcon(appIcon);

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
