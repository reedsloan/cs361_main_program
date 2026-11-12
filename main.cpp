/**
    main.cpp

    A desktop flashcard app where a user can create, browse, search, and delete
    flashcards, create decks, and study a deck
**/

#include "collection.h"
#include "window.h"

#include <QApplication>
#include <QDir>
#include <QMessageBox>
#include <QStandardPaths>

int main(int argc, char *argv[]) {
    QApplication application(argc, argv);
    application.setApplicationName("Flashcards");
    application.setOrganizationName("ReedSloan");

    // save the cards in the app's own data folder
    QString folder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QString file_path = folder + "/cards.json";

    // make the folder, error if it fails
    if (!QDir().mkpath(folder)) {
        QMessageBox::critical(nullptr, "Flashcards", "Could not create the storage folder.");
        return 1;
    }

    Collection collection(file_path);

    // load saved cards, error if it fails
    if (!collection.load()) {
        QMessageBox::critical(nullptr, "Flashcards", "Could not load the saved cards.");
        return 1;
    }

    Window window(collection);
    window.show();

    return QApplication::exec();
}
