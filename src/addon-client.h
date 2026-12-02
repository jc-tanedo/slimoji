#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <functional>
#include <optional>

class QObject;

namespace slimoji {

struct InlinePreferences {
    QString trigger = ":";
    bool excludeTerminals = true;
    bool excludeIDEs = true;
    bool excludeAgents = true;
    QStringList excludedApps;
};

struct SearchResult {
    QString name;
    QString text;
};

class AddonClient {
public:
    using ResultsCallback = std::function<void(QList<SearchResult>, QString)>;

    void search(QObject *receiver, const QString &query, ResultsCallback callback) const;
    void snippets(QObject *receiver, ResultsCallback callback) const;
    void triggerKey(QObject *receiver, std::function<void(QString)> callback) const;
    void preferences(QObject *receiver, std::function<void(std::optional<InlinePreferences>)> callback) const;
    void openInlinePicker(QObject *receiver, std::function<void(bool)> callback) const;

    QString savePreferences(const InlinePreferences &preferences) const;
    QString saveSnippet(const QString &oldName, const QString &name, const QString &text) const;
    QString deleteSnippet(const QString &name) const;
};

} // namespace slimoji
