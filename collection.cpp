/**
    collection.cpp

    Sources:
    https://doc.qt.io/qt-6/qjsondocument.html,
    https://doc.qt.io/qt-6/qsavefile.html
**/

#include "collection.h"

#include <QFile>
#include <QSaveFile>
#include <QJsonObject>
#include <QJsonArray>

Collection::Collection(const QString &file_path) : file_path(file_path) {}

bool Collection::load() {
    QFile file(file_path);

    // a new collection has no save file yet
    if (!file.exists()) {
        return true;
    }

    // open save file
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    // read json
    QJsonParseError error;
    QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);

    // stop if the file is invalid json or is not a json object
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return false;
    }

    QJsonObject data = document.object();

    // stop if either list is missing
    if (!data["decks"].isArray() || !data["cards"].isArray()) {
        return false;
    }

    // clear the lists before loading
    decks.clear();
    cards.clear();

    // load decks
    QJsonArray saved_decks = data["decks"].toArray();

    for (const QJsonValue &value: saved_decks) {
        QJsonObject item = value.toObject();

        Deck deck;
        deck.id = item["id"].toString();
        deck.name = item["name"].toString();

        decks.push_back(deck);
    }

    // load cards
    QJsonArray saved_cards = data["cards"].toArray();

    for (const QJsonValue &value: saved_cards) {
        QJsonObject item = value.toObject();

        Flashcard card;
        card.id = item["id"].toString();
        card.deck_id = item["deck_id"].toString();
        card.front = item["front"].toString();
        card.back = item["back"].toString();

        cards.push_back(card);
    }

    // load the date and count from the last study session
    study_date = QDate::fromString(data["study_date"].toString(), Qt::ISODate);

    study_count = data["study_count"].toInt();

    // start at zero if the saved count is from another day
    if (study_date != QDate::currentDate()) {
        study_date = QDate::currentDate();
        study_count = 0;
    }

    return true;
}

bool Collection::save() {
    // save decks
    QJsonArray saved_decks;

    for (const Deck &deck: decks) {
        QJsonObject item;
        item["id"] = deck.id;
        item["name"] = deck.name;

        saved_decks.append(item);
    }

    // save cards
    QJsonArray saved_cards;

    for (const Flashcard &card: cards) {
        QJsonObject item;
        item["id"] = card.id;
        item["deck_id"] = card.deck_id;
        item["front"] = card.front;
        item["back"] = card.back;

        saved_cards.append(item);
    }

    // store the lists and study count in one object
    QJsonObject data;
    data["decks"] = saved_decks;
    data["cards"] = saved_cards;
    data["study_date"] = study_date.toString(Qt::ISODate);
    data["study_count"] = study_count;

    QJsonDocument document(data);
    QByteArray contents = document.toJson();

    // write to a temporary file so a failed save does not replace the old one
    QSaveFile file(file_path);

    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }

    // stop if not everything was written
    if (file.write(contents) != contents.size()) {
        return false;
    }

    // replace the old file with the new one
    return file.commit();
}
