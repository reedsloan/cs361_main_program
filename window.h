/**
    window.h

    The main window, shows one page at a time and keeps a history of pages for back
**/

#pragma once

#include "collection.h"

#include <QMainWindow>
#include <QVBoxLayout>
#include <QTableWidget>
#include <QPushButton>
#include <QLabel>
#include <QSet>
#include <stack>

// everything needed to draw a page again
struct View {
    QString page = "decks";             // decks, cards, edit, study, or finished
    QString deck_id;                    // deck being edited or studied
    QString search;                     // text in the search box
    std::vector<Flashcard> study_cards; // cards in this study session
    int index = 0;                      // which study card is showing
    int session = 0;                    // study session number
    bool answer = false;                // true when the answer is showing
};

class Window : public QMainWindow {
public:
    Window(Collection &collection);

private:
    Collection &collection;        // the saved decks and cards
    View view;                     // the page showing now
    std::stack<View> history;      // previous pages, top is the last one, for back
    QVBoxLayout *body = nullptr;   // everything under the nav bar
    QTableWidget *table = nullptr; // card table
    QLabel *empty = nullptr;       // empty table message
    QPushButton *remove = nullptr; // delete card button
    QString status;                // message like "Card saved"
    Flashcard deleted;             // last deleted card, for undo
    int deleted_position = -1;     // where it was, -1 if there's nothing to undo
    int next_session = 1;          // number for the next study session
    QSet<QString> counted;         // cards already counted, as "session:card id"

    // pages
    void render();
    void navigate(View next);
    void go_back();
    void decks_page();
    void cards_page();
    void fill_cards();
    void study_page();

    // deck and card actions
    void create_deck();
    void rename_deck();
    void delete_deck();
    void add_card();
    void delete_card();
    void undo();
    void start_study(const QString &id);
    void advance();

    // helpers
    bool valid_deck_name(const QString &name, const QString &except_id = "");
    bool save_change(const Collection &before);
    QString deck_name(const QString &id) const;
    QPushButton *button(const QString &text, QBoxLayout *layout);
};
