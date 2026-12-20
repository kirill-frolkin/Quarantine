#include "interface/ui.h"
#include <sys/stat.h>
using namespace std;

int main(int argc, char **argv) {
    umask(0077);
    QApplication app(argc,argv);
    app.setApplicationName("Менеджер карантина");
    QLocale::setDefault(QLocale(QLocale::Russian,QLocale::Russia));
    QTranslator translator;
    translator.load("qtbase_ru", QLibraryInfo::location(QLibraryInfo::TranslationsPath));
    app.installTranslator(&translator);
    applyStyle();
    try {
        if (app.arguments().contains("--demo")) {
            QTemporaryDir temporary;
            qputenv("TRAINING_ONLY", "1");
            qputenv("QUARANTINE_DEMO", "1");
            require(temporary.isValid() && QDir::setCurrent(temporary.path()), "Не удалось открыть демонстрацию.");
            Database demo;
            runDemo(demo);
            return 0;
        }
        QString path = qEnvironmentVariable("QUARANTINE_DATA", QCoreApplication::applicationDirPath()+"/data");
        require(QDir().mkpath(path) && QDir::setCurrent(path), "Не удалось открыть каталог данных.");
        QString root = QDir::currentPath();
        qputenv("PROFILE_ROOT", root.toUtf8());
        QLockFile lock(root + "/session.lock");
        require(lock.tryLock(), "Журнал уже открыт или каталог недоступен для записи.");
        Database db;
        db.onLogError = [] {
            QMessageBox::warning(QApplication::activeModalWidget(), "Журнал действий",
                "Событие не записано. Проверьте свободное место и права на запись.");
        };
        QString user;
        while (login(db,user)) {
            db.initialize();
            prepareSamples();
            bool logout = dashboard(db,user);
            db.log("Выход из системы", user);
            if (!logout) break;
            require(QDir::setCurrent(root), "Каталог данных недоступен.");
            user.clear();
        }
    } catch (const exception &e) {
        showError(nullptr,e);
        return 1;
    }
    return 0;
}
