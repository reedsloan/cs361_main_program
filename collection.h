/**
    collection.h

    The flashcard data including decks, cards, and statistics
**/

#pragma once

#include <QString>
#include <QDate>
#include <vector>

// flashcard data
struct Flashcard {
    QString id;      // unique id
    QString deck_id; // id of the deck it belongs to
    QString front;   // question
    QString back;    // answer
};

// deck data
struct Deck {
    QString id;   // unique id
    QString name; // deck name shown in the app
};

class Collection {
public:
    Collection(const QString &file_path);

    // load and save
    bool load();
    bool save();

    // decks and cards
    std::vector<Deck> decks;
    std::vector<Flashcard> cards;

    // study count
    QDate study_date;    // the day study_count is for
    int study_count = 0; // cards studied that day

private:
    QString file_path; // where the json save file is
};
