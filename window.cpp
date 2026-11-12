/**
    window.cpp

    Sources:
    https://doc.qt.io/qt-6/qmainwindow.html,
    https://doc.qt.io/qt-6/qtablewidget.html,
    https://doc.qt.io/qt-6/qinputdialog.html,
    https://doc.qt.io/qt-6/qdialogbuttonbox.html,
    https://doc.qt.io/qt-6/qmessagebox.html
**/

#include "window.h"

#include <QComboBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QUuid>
#include <algorithm>

using namespace std;

Window::Window(Collection &collection) : collection(collection) {
    // set up the window
    setWindowTitle("Flashcards");
    resize(900, 650);
    setMinimumSize(650, 450);

    // draw the first page
    render();
}

QPushButton *Window::button(const QString &text, QBoxLayout *layout) {
    // add button
    QPushButton *control = new QPushButton(text);
    layout->addWidget(control);
    return control;
}

QString Window::deck_name(const QString &id) const {
    // find deck name
    for (const Deck &deck: collection.decks) {
        if (deck.id == id) return deck.name;
    }

    return ""; // not found
}

bool Window::save_change(const Collection &before) {
    if (collection.save()) return true; // saved

    // restore the previous collection if the change could not be saved
    collection = before;

    QMessageBox::warning(this, "Could Not Save",
                         "Your change could not be saved. Please try again.");

    return false;
}

void Window::render() {
    // clear old page
    QWidget *old = takeCentralWidget();
    if (old) old->deleteLater();

    // make the page layout
    QWidget *page = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(16);

    // make the nav buttons
    QHBoxLayout *nav = new QHBoxLayout;
    QPushButton *decks = button("Decks", nav);
    QPushButton *add = button("Add Card", nav);
    QPushButton *cards = button("View Cards", nav);
    nav->addStretch();
    QPushButton *back = button("Back", nav);

    // disable back if history is empty
    back->setEnabled(!history.empty());

    // highlight current page
    decks->setCheckable(true);
    cards->setCheckable(true);
    decks->setChecked(view.page != "cards");
    cards->setChecked(view.page == "cards");

    // connect the nav buttons
    connect(decks, &QPushButton::clicked, this, [this] { navigate(View()); });
    connect(cards, &QPushButton::clicked, this, [this] {
        View next;
        next.page = "cards";
        navigate(next);
    });
    connect(add, &QPushButton::clicked, this, &Window::add_card);
    connect(back, &QPushButton::clicked, this, &Window::go_back);
    layout->addLayout(nav);

    // make the page body
    body = new QVBoxLayout;
    body->setSpacing(12);
    layout->addLayout(body, 1);
    setCentralWidget(page);

    // render current page
    if (view.page == "decks") decks_page();
    else if (view.page == "cards" || view.page == "edit") cards_page();
    else study_page();
}

void Window::navigate(View next) {
    // same page, don't add it to history twice, just redraw so its nav button stays dark
    if (next.page == view.page && next.deck_id == view.deck_id &&
        next.index == view.index && next.answer == view.answer &&
        next.session == view.session) {
        render();
        return;
    }

    // save the current view for back
    history.push(view);
    view = next;

    // clear the message and undo when leaving the page
    status.clear();
    deleted_position = -1;
    render();
}

void Window::go_back() {
    if (history.empty()) return; // nothing to go back to

    // restore previous view
    view = history.top();
    history.pop(); // remove it from the history

    // skip study cards that were deleted since then
    if (view.page == "study") {
        QString id = view.study_cards.at(view.index).id;

        // keep only the cards that still exist
        vector<Flashcard> remaining;
        int new_index = -1;
        for (const Flashcard &study_card: view.study_cards) {
            for (const Flashcard &card: collection.cards) {
                if (card.id == study_card.id) {
                    // find where the current card ended up
                    if (card.id == id) new_index = static_cast<int>(remaining.size());
                    remaining.push_back(study_card);
                }
            }
        }

        if (new_index == -1) {
            // the card is gone, go back one more
            if (!history.empty()) {
                go_back();
                return;
            }

            // nothing left, go to decks
            view = View();
        } else {
            view.study_cards = remaining;
            view.index = new_index;
        }
    }

    // clear the message and undo when leaving the page
    status.clear();
    deleted_position = -1;
    render();
}

void Window::decks_page() {
    // make the deck table
    body->addWidget(new QLabel("Decks"));
    QTableWidget *list = new QTableWidget(static_cast<int>(collection.decks.size()), 3);
    list->setHorizontalHeaderLabels({"Deck", "Cards", ""});
    list->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    list->verticalHeader()->hide();
    list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    list->setSelectionBehavior(QAbstractItemView::SelectRows);
    list->setSelectionMode(QAbstractItemView::SingleSelection);

    // add a row for each deck
    for (int i = 0; i < static_cast<int>(collection.decks.size()); i++) {
        const Deck &deck = collection.decks[i];

        // count cards
        int count = 0;
        for (const Flashcard &card: collection.cards) {
            if (card.deck_id == deck.id) count++;
        }
        list->setItem(i, 0, new QTableWidgetItem(deck.name));
        list->setItem(i, 1, new QTableWidgetItem(QString::number(count)));

        // add the edit button
        QPushButton *edit = new QPushButton("Edit");
        list->setCellWidget(i, 2, edit);
        QString id = deck.id; // copy the id for the lambda
        connect(edit, &QPushButton::clicked, this, [this, id] {
            View next;
            next.page = "edit";
            next.deck_id = id;
            navigate(next);
        });
        list->setRowHeight(i, 40);
    }

    // start studying on click or enter
    connect(list, &QTableWidget::cellClicked, this, [this](int row, int column) {
        if (column < 2) start_study(collection.decks.at(row).id);
    });
    connect(list, &QTableWidget::cellActivated, this, [this](int row, int column) {
        if (column < 2) start_study(collection.decks.at(row).id);
    });
    body->addWidget(list, 1);

    // show a message if there are no decks
    if (collection.decks.empty()) body->addWidget(new QLabel("No decks created."));

    // show how many cards were studied today
    int today = collection.study_date == QDate::currentDate() ? collection.study_count : 0;
    body->addWidget(new QLabel(QString("Studied %1 cards today.").arg(today)));

    // add the create deck button
    QHBoxLayout *controls = new QHBoxLayout;
    QPushButton *create = button("Create Deck", controls);
    controls->addStretch();
    connect(create, &QPushButton::clicked, this, &Window::create_deck);
    body->addLayout(controls);
}

bool Window::valid_deck_name(const QString &name, const QString &except_id) {
    // check that the name isn't blank or already used
    QString title = except_id.isEmpty() ? "Create Deck" : "Rename Deck"; // popup title
    if (name.isEmpty()) {
        QMessageBox::information(this, title, "Enter a deck name.");
        return false;
    }

    // check for a duplicate, skipping the deck being renamed
    for (const Deck &deck: collection.decks) {
        if (deck.id != except_id && deck.name.compare(name, Qt::CaseInsensitive) == 0) {
            QMessageBox::information(this, title, "That deck already exists.");
            return false;
        }
    }
    return true;
}

void Window::create_deck() {
    // ask for the deck name
    bool accepted; // true if OK was clicked
    QString name = QInputDialog::getText(this, "Create Deck", "Deck name",
                                         QLineEdit::Normal, "", &accepted).trimmed();
    if (!accepted) return;

    if (!valid_deck_name(name)) return;

    // save the new deck
    Collection before = collection;
    collection.decks.push_back({QUuid::createUuid().toString(QUuid::WithoutBraces), name});
    if (save_change(before)) render();
}

void Window::rename_deck() {
    // ask for the new name
    bool accepted; // true if OK was clicked
    QString name = QInputDialog::getText(this, "Rename Deck", "Deck name",
                                         QLineEdit::Normal, deck_name(view.deck_id),
                                         &accepted).trimmed();
    if (!accepted) return;

    if (!valid_deck_name(name, view.deck_id)) return;

    // save the new name
    Collection before = collection;
    for (Deck &deck: collection.decks) {
        if (deck.id == view.deck_id) deck.name = name;
    }
    if (save_change(before)) {
        status = "Deck name saved";
        render();
    }
}

void Window::delete_deck() {
    // delete the deck being edited and all of its cards
    QString id = view.deck_id;
    if (id.isEmpty()) return; // no deck open

    // count the deck's cards
    int count = 0;
    for (const Flashcard &card: collection.cards) {
        if (card.deck_id == id) count++;
    }

    // confirm before deleting the deck
    QMessageBox question(this);
    question.setWindowTitle("Delete Deck");
    question.setTextFormat(Qt::PlainText);
    question.setText(QString("Delete %1 and all %2 cards in it?").arg(deck_name(id)).arg(count));
    question.setInformativeText("This cannot be undone.");
    QPushButton *cancel = question.addButton(QMessageBox::Cancel);
    QPushButton *confirm = question.addButton("Delete Deck", QMessageBox::DestructiveRole);
    question.setDefaultButton(cancel);
    question.exec();
    if (question.clickedButton() != confirm) return;

    // keep every card and deck that isn't part of this deck
    Collection before = collection;
    vector<Flashcard> kept_cards;
    for (const Flashcard &card: collection.cards) {
        if (card.deck_id != id) kept_cards.push_back(card);
    }
    vector<Deck> kept_decks;
    for (const Deck &deck: collection.decks) {
        if (deck.id != id) kept_decks.push_back(deck);
    }
    collection.cards = kept_cards;
    collection.decks = kept_decks;
    if (!save_change(before)) return;

    // clear back and undo so the deck can't come back
    history = stack<View>();
    deleted = Flashcard();
    deleted_position = -1;
    view = View();
    status.clear();
    render();
}

void Window::cards_page() {
    // show the page title
    QLabel *title = new QLabel(view.page == "edit" ? deck_name(view.deck_id) : "All Cards");
    title->setTextFormat(Qt::PlainText);
    body->addWidget(title);

    // add the rename and delete deck buttons
    if (view.page == "edit") {
        QHBoxLayout *row = new QHBoxLayout;
        QPushButton *rename = button("Rename Deck", row);
        QPushButton *delete_deck_button = button("Delete Deck", row);
        row->addStretch();
        connect(rename, &QPushButton::clicked, this, &Window::rename_deck);
        connect(delete_deck_button, &QPushButton::clicked, this, &Window::delete_deck);
        body->addLayout(row);
    }

    // add the search box and clear button
    QHBoxLayout *search_row = new QHBoxLayout;
    QLineEdit *search = new QLineEdit(view.search);
    search->setPlaceholderText("Search cards");
    search->setAccessibleName("Search cards");
    search_row->addWidget(search);
    QPushButton *clear = button("Clear", search_row);
    body->addLayout(search_row);

    // make the card table
    table = new QTableWidget(0, 3);
    table->setHorizontalHeaderLabels({"Front", "Back", "Deck"});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->hide();
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    body->addWidget(table, 1);

    // add the empty table message
    empty = new QLabel;
    body->addWidget(empty);

    // add the delete and undo buttons
    QHBoxLayout *controls = new QHBoxLayout;
    remove = button("Delete", controls);
    controls->addStretch();
    controls->addWidget(new QLabel(status));
    QPushButton *restore = button("Undo", controls);
    restore->setVisible(deleted_position >= 0); // only shows after a delete
    body->addLayout(controls);

    // update the results on every keystroke
    connect(search, &QLineEdit::textChanged, this, [this](const QString &text) {
        view.search = text;
        fill_cards();
    });

    // clear search
    connect(clear, &QPushButton::clicked, search, &QLineEdit::clear);

    // enable delete when a card is selected
    connect(table, &QTableWidget::itemSelectionChanged, this, [this] {
        remove->setEnabled(!table->selectedItems().empty());
    });
    connect(remove, &QPushButton::clicked, this, &Window::delete_card);
    connect(restore, &QPushButton::clicked, this, &Window::undo);

    fill_cards();
}

void Window::fill_cards() {
    // empty the table and refill it
    table->setRowCount(0);
    for (const Flashcard &card: collection.cards) {
        // only show cards from this deck on the edit page
        if (view.page == "edit" && card.deck_id != view.deck_id) continue;
        QString name = deck_name(card.deck_id);

        // skip cards that don't match the search
        if (!card.front.contains(view.search, Qt::CaseInsensitive) &&
            !card.back.contains(view.search, Qt::CaseInsensitive) &&
            !name.contains(view.search, Qt::CaseInsensitive))
            continue;

        // add a row, store the id so delete finds the card
        int row = table->rowCount();
        table->insertRow(row);
        QTableWidgetItem *front = new QTableWidgetItem(card.front);
        front->setData(Qt::UserRole, card.id);
        front->setToolTip(card.front);
        QTableWidgetItem *back = new QTableWidgetItem(card.back);
        back->setToolTip(card.back);
        table->setItem(row, 0, front);
        table->setItem(row, 1, back);
        table->setItem(row, 2, new QTableWidgetItem(name));
    }

    // fit long cards
    table->resizeRowsToContents();

    // show why the table is empty
    empty->setText(view.search.isEmpty() ? "No cards yet" : "No matching cards");
    empty->setVisible(table->rowCount() == 0);

    // disable delete until a card is selected
    remove->setEnabled(false);
}

void Window::add_card() {
    // stop if there are no decks
    if (collection.decks.empty()) {
        QMessageBox::information(this, "Add Card", "Create a deck first.");
        return;
    }

    // make the add card popup
    QDialog dialog(this);
    dialog.setWindowTitle("Add Card");
    dialog.resize(460, 380);
    QVBoxLayout *layout = new QVBoxLayout(&dialog);

    // add the benefit text and help button
    QHBoxLayout *help_row = new QHBoxLayout;
    help_row->addWidget(new QLabel("Make cards to practice what you are learning."));
    QPushButton *help = button("?", help_row);
    help->setFixedSize(24, 24);
    help->setStyleSheet("QPushButton { background-color: #303030; border: none; "
                       "border-radius: 12px; padding: 0; }"
                       "QPushButton:pressed { background-color: #404040; }");
    help->setAccessibleName("How to add a card");
    layout->addLayout(help_row);

    // show the steps when ? is clicked
    connect(help, &QPushButton::clicked, &dialog, [&dialog] {
        QMessageBox::information(&dialog,
                                 "How to add a card",
                                 "1. Choose a deck.\n"
                                 "2. Type the question on the front.\n"
                                 "3. Type the answer on the back.\n"
                                 "4. Click Save.");
    });

    // add the deck dropdown, start on the current deck
    QComboBox *decks = new QComboBox;
    for (const Deck &deck: collection.decks) decks->addItem(deck.name, deck.id);
    int selected = decks->findData(view.deck_id);
    if (selected >= 0) decks->setCurrentIndex(selected);

    // make the front and back boxes, tab moves to the next box
    QPlainTextEdit *front = new QPlainTextEdit;
    QPlainTextEdit *back = new QPlainTextEdit;
    front->setTabChangesFocus(true);
    back->setTabChangesFocus(true);

    // put the form together
    QFormLayout *form = new QFormLayout;
    form->addRow("Deck", decks);
    form->addRow("Front", front);
    form->addRow("Back", back);
    layout->addLayout(form);

    // add the save and cancel buttons
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Save |
                                                     QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    // only close if both sides are filled in and it saved
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [this, &dialog, decks, front, back] {
        QString front_text = front->toPlainText().trimmed();
        QString back_text = back->toPlainText().trimmed();
        if (front_text.isEmpty() || back_text.isEmpty()) {
            QMessageBox::information(&dialog, "Add Card", "Fill in both sides.");
            return;
        }

        Collection before = collection;
        collection.cards.push_back({
            QUuid::createUuid().toString(QUuid::WithoutBraces),
            decks->currentData().toString(),
            front_text,
            back_text
        });
        if (save_change(before)) dialog.accept();
    });

    // stop if cancelled
    if (dialog.exec() != QDialog::Accepted) return;

    // go to a card list that shows the new card
    QString new_deck_id = decks->currentData().toString(); // the deck the card went into
    if (view.page == "edit" && view.deck_id != new_deck_id) {
        // added to a different deck, so open that deck
        View next;
        next.page = "edit";
        next.deck_id = new_deck_id;
        navigate(next);
    } else if (view.page != "cards" && view.page != "edit") {
        View next;
        next.page = "cards";
        navigate(next);
    }
    view.search.clear(); // so the search doesn't hide it
    status = "Card saved";
    render();
}

void Window::delete_card() {
    // get the selected card
    int row = table->currentRow();
    if (row < 0) return;
    QString id = table->item(row, 0)->data(Qt::UserRole).toString();

    // find the card in the collection
    for (int i = 0; i < static_cast<int>(collection.cards.size()); i++) {
        if (collection.cards[i].id != id) continue;
        Flashcard card = collection.cards[i];

        // make the delete confirmation
        QMessageBox question(this);
        question.setWindowTitle("Delete Card");
        question.setTextFormat(Qt::PlainText);
        question.setText("Delete " + card.front + "?");
        question.setInformativeText("Undo is available until you leave this page. "
                                    "Only the latest deletion can be undone.");

        // default to cancel so enter doesn't delete
        QPushButton *cancel = question.addButton(QMessageBox::Cancel);
        QPushButton *confirm = question.addButton("Delete", QMessageBox::DestructiveRole);
        question.setDefaultButton(cancel);

        // stop if they didn't click delete
        question.exec();
        if (question.clickedButton() != confirm) return;

        // delete and save, keep the card for undo
        Collection before = collection;
        collection.cards.erase(collection.cards.begin() + i);
        if (save_change(before)) {
            deleted = card;
            deleted_position = i;
            status = "Card deleted";
            render();
        }
        return;
    }
}

void Window::undo() {
    // nothing to undo
    if (deleted_position < 0) return;

    // put the card back where it was (or at the end if the list got shorter) and save
    Collection before = collection;
    int position = min(deleted_position, static_cast<int>(collection.cards.size()));
    collection.cards.insert(collection.cards.begin() + position, deleted);
    if (save_change(before)) {
        deleted_position = -1;
        status = "Card restored";
        render();
    }
}

void Window::start_study(const QString &id) {
    // make a new study page
    View next;
    next.page = "study";
    next.deck_id = id;

    // copy the deck's cards into the session
    for (const Flashcard &card: collection.cards) {
        if (card.deck_id == id) next.study_cards.push_back(card);
    }

    // stop if the deck is empty
    if (next.study_cards.empty()) {
        QMessageBox::information(this, "Study", "This deck has no cards yet.");
        return;
    }

    // give the session its own number
    next.session = next_session++;
    navigate(next);
}

void Window::study_page() {
    // draw the finished page
    if (view.page == "finished") {
        body->addWidget(new QLabel("All done!"));
        body->addWidget(new QLabel(QString("You studied %1 cards.").arg(view.study_cards.size())));

        // add a decks button to go home
        QHBoxLayout *controls = new QHBoxLayout;
        QPushButton *decks = button("Decks", controls);
        controls->addStretch();
        body->addLayout(controls);
        connect(decks, &QPushButton::clicked, this, [this] { navigate(View()); });
        body->addStretch();
        return;
    }

    // show the deck name and progress
    QLabel *name = new QLabel(deck_name(view.deck_id));
    name->setTextFormat(Qt::PlainText);
    body->addWidget(name);
    QString progress = QString("%1 / %2").arg(view.index + 1).arg(view.study_cards.size());
    body->addWidget(new QLabel(progress));

    // make the scroll area for the card
    QScrollArea *area = new QScrollArea;
    area->setWidgetResizable(true);
    QWidget *panel = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(panel);
    layout->addStretch();

    // show the question in big text
    const Flashcard &card = view.study_cards.at(view.index);
    QLabel *front = new QLabel(card.front);
    front->setTextFormat(Qt::PlainText);
    front->setWordWrap(true);
    front->setAlignment(Qt::AlignCenter);
    QFont font = front->font();
    font.setPointSize(26);
    front->setFont(font);
    layout->addWidget(front);

    // show the answer once revealed
    if (view.answer) {
        QLabel *answer = new QLabel(card.back);
        answer->setTextFormat(Qt::PlainText);
        answer->setWordWrap(true);
        answer->setAlignment(Qt::AlignCenter);
        layout->addWidget(answer);
    }
    layout->addStretch();
    area->setWidget(panel);
    body->addWidget(area, 1);

    // pick the button label
    QString label = "Show answer";
    bool last_card = view.index + 1 == static_cast<int>(view.study_cards.size());
    if (view.answer && last_card) label = "Finish";
    else if (view.answer) label = "Next";

    // add the study button
    QHBoxLayout *controls = new QHBoxLayout;
    QPushButton *next = button(label, controls);
    controls->addStretch();
    body->addLayout(controls);
    connect(next, &QPushButton::clicked, this, &Window::advance);
}

void Window::advance() {
    // question and answer are separate views so back works
    View next = view;
    if (!view.answer) {
        // reveal answer
        next.answer = true;
    } else {
        // count each card once per session, even if the user goes back
        QString key = QString::number(view.session) + ":" + view.study_cards.at(view.index).id;
        if (!counted.contains(key)) {
            Collection before = collection;

            // start the count over on a new day
            if (collection.study_date != QDate::currentDate()) collection.study_count = 0;
            collection.study_date = QDate::currentDate();
            collection.study_count++;

            if (!save_change(before)) return; // stop if the save fails
            counted.insert(key);
        }

        // go to the next card, or finish after the last one
        next.index++;
        next.answer = false;
        if (next.index == static_cast<int>(next.study_cards.size())) next.page = "finished";
    }
    navigate(next);
}
