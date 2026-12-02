#include "addon-client.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <utility>

namespace slimoji {
namespace {

constexpr int timeoutMs = 1200;

QDBusMessage request(const QString &method, const QVariantList &arguments) {
    auto message = QDBusMessage::createMethodCall(
        "org.fcitx.Fcitx5", "/slimoji", "org.slimoji.Slimoji", method);
    message.setArguments(arguments);
    return message;
}

QString replyError(const QDBusMessage &reply, const QString &invalidReply) {
    if (reply.type() != QDBusMessage::ErrorMessage)
        return invalidReply;
    if (reply.errorName() == "org.freedesktop.DBus.Error.ServiceUnknown" ||
        reply.errorName() == "org.freedesktop.DBus.Error.UnknownObject" ||
        reply.errorName() == "org.freedesktop.DBus.Error.UnknownMethod")
        return "Start Fcitx 5 with the Slimoji addon, then choose Refresh.";
    return reply.errorMessage().isEmpty() ? invalidReply : reply.errorMessage();
}

void requestAsync(QObject *receiver, const QString &method, const QVariantList &arguments,
                  std::function<void(const QDBusMessage &)> callback) {
    auto pending = QDBusConnection::sessionBus().asyncCall(request(method, arguments), timeoutMs);
    auto *watcher = new QDBusPendingCallWatcher(pending, receiver);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, receiver,
                     [callback = std::move(callback)](QDBusPendingCallWatcher *finished) {
        const auto reply = finished->reply();
        finished->deleteLater();
        callback(reply);
    });
}

void requestResults(QObject *receiver, const QString &method, const QVariantList &arguments,
                    AddonClient::ResultsCallback callback) {
    requestAsync(receiver, method, arguments, [callback = std::move(callback)](const QDBusMessage &reply) {
        if (reply.type() != QDBusMessage::ReplyMessage || reply.signature() != "a(ss)") {
            callback({}, replyError(reply, "Could not read the results."));
            return;
        }
        QList<SearchResult> results;
        const auto rows = qvariant_cast<QDBusArgument>(reply.arguments().first());
        rows.beginArray();
        while (!rows.atEnd()) {
            SearchResult row;
            rows.beginStructure();
            rows >> row.name >> row.text;
            rows.endStructure();
            results.push_back(std::move(row));
        }
        rows.endArray();
        callback(std::move(results), {});
    });
}

QString write(const QString &method, const QVariantList &arguments) {
    const auto reply = QDBusConnection::sessionBus().call(request(method, arguments), QDBus::Block, timeoutMs);
    const QDBusReply<QString> result(reply);
    return result.isValid() ? result.value() : replyError(reply, "Could not confirm the change with Fcitx.");
}

} // namespace

void AddonClient::search(QObject *receiver, const QString &query, ResultsCallback callback) const {
    requestResults(receiver, "Search", {query}, std::move(callback));
}

void AddonClient::snippets(QObject *receiver, ResultsCallback callback) const {
    requestResults(receiver, "Snippets", {}, std::move(callback));
}

void AddonClient::triggerKey(QObject *receiver, std::function<void(QString)> callback) const {
    requestAsync(receiver, "TriggerKey", {}, [callback = std::move(callback)](const QDBusMessage &reply) {
        callback(QDBusReply<QString>(reply).value());
    });
}

void AddonClient::preferences(QObject *receiver, std::function<void(std::optional<InlinePreferences>)> callback) const {
    requestAsync(receiver, "InlinePreferences", {}, [callback = std::move(callback)](const QDBusMessage &reply) {
        if (reply.type() != QDBusMessage::ReplyMessage || reply.signature() != "sbbbas") {
            callback(std::nullopt);
            return;
        }
        const auto values = reply.arguments();
        callback(InlinePreferences{values[0].toString(), values[1].toBool(), values[2].toBool(),
                                   values[3].toBool(), values[4].toStringList()});
    });
}

void AddonClient::openInlinePicker(QObject *receiver, std::function<void(bool)> callback) const {
    requestAsync(receiver, "OpenInlinePicker", {}, [callback = std::move(callback)](const QDBusMessage &reply) {
        callback(QDBusReply<bool>(reply).value());
    });
}

QString AddonClient::savePreferences(const InlinePreferences &preferences) const {
    return write("SetInlinePreferences", {preferences.trigger, preferences.excludeTerminals,
        preferences.excludeIDEs, preferences.excludeAgents, preferences.excludedApps});
}

QString AddonClient::saveSnippet(const QString &oldName, const QString &name, const QString &text) const {
    return write("SaveSnippet", {oldName, name, text});
}

QString AddonClient::deleteSnippet(const QString &name) const {
    return write("DeleteSnippet", {name});
}

} // namespace slimoji
