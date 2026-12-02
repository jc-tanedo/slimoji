#include <algorithm>
#include <array>
#include <map>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <dbus_public.h>
#include <emoji_public.h>
#include <fcitx-config/iniparser.h>
#include <fcitx-utils/dbus/objectvtable.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/stringutils.h>
#include <fcitx-utils/utf8.h>
#include <fcitx/addonfactory.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputcontextmanager.h>
#include <fcitx/inputcontextproperty.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>
#include <fcitx/surroundingtext.h>

namespace {

using namespace fcitx;

constexpr auto configPath = "conf/slimoji.conf";
constexpr size_t maxQuery = 64;
constexpr size_t maxResults = 150;
constexpr size_t inlineResults = 8;

using Row = dbus::DBusStruct<std::string, std::string>;
using Rows = std::vector<Row>;

struct InlineSettings {
    char trigger = ':';
    bool excludeTerminals = true;
    bool excludeIDEs = true;
    bool excludeAgents = true;
    std::vector<std::string> excludedApps;
};

constexpr std::string_view terminalApps[] = {
    "alacritty", "blackbox", "foot", "footclient", "ghostty", "gnome-terminal",
    "guake", "kgx", "kitty", "konsole", "lxterminal", "mate-terminal", "ptyxis",
    "qterminal", "rxvt", "terminal", "terminator", "terminology", "tilix", "urxvt",
    "warp-terminal", "dev.warp.warp", "wezterm", "wezterm-gui", "xfce4-terminal",
    "xterm", "yakuake",
};

constexpr std::string_view ideApps[] = {
    "android-studio", "antigravity", "clion", "code", "code-insiders", "code-oss",
    "cursor", "datagrip", "eclipse", "fleet", "goland", "idea", "idea-ce", "idea-ultimate",
    "intellij-idea-community", "intellij-idea-ultimate", "kdevelop", "netbeans", "phpstorm",
    "pycharm", "pycharm-ce", "pycharm-community", "pycharm-professional", "qtcreator",
    "rider", "rubymine", "rustrover", "sublime_text", "vscode", "vscodium", "webstorm",
    "windsurf", "zed", "zed-editor",
};

constexpr std::string_view agentApps[] = {
    "aider", "anythingllm", "chatgpt", "chatgpt-desktop", "cherry-studio", "cherrystudio",
    "claude", "claude-code", "claude-desktop", "codex", "codex-desktop", "gemini-cli",
    "openai-codex", "openclaw", "opencode", "opencode-desktop", "ai.opencode.desktop",
    "pi-coding-agent",
};

std::string applicationId(std::string_view value) {
    auto id = stringutils::trim(value);
    if (id.starts_with('/'))
        id.erase(0, id.rfind('/') + 1);
    for (char &ch : id) {
        if (ch >= 'A' && ch <= 'Z')
            ch += 'a' - 'A';
    }
    if (id.ends_with(".desktop"))
        id.resize(id.size() - std::string_view(".desktop").size());
    return id;
}

std::string_view shortApplicationId(std::string_view value) {
    const auto dot = value.rfind('.');
    return dot == std::string_view::npos ? value : value.substr(dot + 1);
}

struct Entry {
    std::string name;
    std::string text;
    std::string_view keywords{};
};

const std::array<Entry, 16> common{{
    {"smile", "😄", "happy cheerful grin pleased"},
    {"heart", "❤️", "love affection adore romance"},
    {"joy", "😂", "laugh laughing funny hilarious lol lmao"},
    {"thumbsup", "👍", "approve agree good-job nice like"},
    {"+1", "👍"}, {"thumbs-up", "👍"},
    {"rocket", "🚀", "launch liftoff blastoff spaceship deploy"},
    {"fire", "🔥", "flame flames lit burn burning hype"},
    {"wave", "👋", "hi hello hey goodbye bye welcome"},
    {"tada", "🎉", "party celebrate celebration congrats congratulations hooray"},
    {"thinking", "🤔", "hmm wonder wondering ponder consider unsure"},
    {"eyes", "👀", "look looking stare staring gaze watch watching see seeing peek peeking side-eye "
                 "notice observe eyeballs attention curious curiosity"},
    {"sparkles", "✨", "shine shiny glitter magic sparkle"},
    {"check", "✅", "done complete correct success passed verified"},
    {"shrug", "¯\\_(ツ)_/¯", "whatever dunno indifferent"},
    {"table-flip", "(╯°□°)╯︵ ┻━┻"},
}};

// Add search terms for popular reactions beyond the default suggestions.
const Entry relatedEmoji[] = {
    {"loudly-crying-face", "😭", "sob sobbing crying bawl tears devastated"},
    {"face-with-peeking-eye", "🫣", "peek peeking hide hiding embarrassed"},
    {"smiling-face-with-heart-eyes", "😍", "adore crush infatuated heart-eyes"},
    {"rolling-on-the-floor-laughing", "🤣", "rofl lmfao hilarious hysterical"},
    {"face-with-rolling-eyes", "🙄", "eyeroll eye-roll annoyed annoyed-at unimpressed"},
    {"facepalm", "🤦", "face-palm fail frustrated embarrassed seriously"},
    {"exploding-head", "🤯", "mind-blown mindblown stunned amazed shocking"},
    {"skull", "💀", "dead dying rip im-dead"},
    {"smiling-face-with-sunglasses", "😎", "cool chill stylish sunglasses"},
    {"saluting-face", "🫡", "salute respect understood roger"},
    {"clapping-hands", "👏", "applause bravo well-done well-played"},
    {"folded-hands", "🙏", "please thanks thank-you grateful appreciate prayer"},
    {"raising-hands", "🙌", "hooray yay victory praise celebrate"},
    {"handshake", "🤝", "deal agreed agreement partnership teamwork"},
    {"hundred-points", "💯", "perfect nailed-it one-hundred full-marks"},
    {"light-bulb", "💡", "idea brainstorm inspiration eureka tip"},
    {"warning", "⚠️", "caution beware alert heads-up hazard"},
    {"hourglass-not-done", "⏳", "wait waiting pending loading patience"},
    {"speech-balloon", "💬", "chat message talk comment conversation"},
    {"zzz", "💤", "sleep snooze tired sleepy nap"},
    {"sun", "☀️", "sunny sunshine daylight"},
    {"hot-beverage", "☕", "coffee caffeine espresso latte tea"},
};

bool queryCharacter(uint32_t character) {
    return (character >= 'a' && character <= 'z') ||
           (character >= 'A' && character <= 'Z') ||
           (character >= '0' && character <= '9') ||
           character == '-' || character == '_' || character == '+';
}

bool validTrigger(std::string_view value) {
    return value.size() == 1 && value.front() >= '!' && value.front() <= '~' &&
           !queryCharacter(value.front());
}

std::string searchKey(std::string text) {
    for (char &character : text) {
        if (character >= 'A' && character <= 'Z')
            character += 'a' - 'A';
        if (character == '_' || character == ' ')
            character = '-';
    }
    return text;
}

enum class SearchRank { ExactName, ExactText, Keyword, Prefix, WordPrefix, KeywordPrefix, Substring, None };

SearchRank nameRank(std::string_view name, std::string_view query, std::string_view wordPrefix) {
    if (name == query)
        return SearchRank::ExactName;
    if (name.starts_with(query))
        return SearchRank::Prefix;
    if (name.find(wordPrefix) != std::string::npos)
        return SearchRank::WordPrefix;
    if (name.find(query) != std::string::npos)
        return SearchRank::Substring;
    return SearchRank::None;
}

SearchRank keywordRank(std::string_view keywords, std::string_view query) {
    if (keywords.empty() || query.empty())
        return SearchRank::None;
    auto rank = SearchRank::None;
    for (const auto word : keywords | std::views::split(' ')) {
        const std::string_view keyword(word.begin(), word.end());
        if (keyword == query)
            return SearchRank::Keyword;
        if (query.size() >= 2 && keyword.starts_with(query))
            rank = SearchRank::KeywordPrefix;
    }
    return rank;
}

class Composition : public InputContextProperty {
public:
    bool active = false;
    char delimiter = ':';
    std::string prefix;
    std::string query;
};

class Slimoji : public AddonInstance, public dbus::ObjectVTable<Slimoji> {
public:
    explicit Slimoji(Instance *instance) : instance_(instance) {
        reloadConfig();
        instance_->inputContextManager().registerProperty("slimoji", &state_);
        if (auto *module = instance_->addonManager().addon("dbus", true)) {
            if (auto *bus = module->call<IDBusModule::bus>();
                !bus || !bus->addObjectVTable("/slimoji", "org.slimoji.Slimoji", *this)) {
                FCITX_ERROR() << "Could not register the Slimoji desktop interface";
            }
        }

        handlers_.push_back(instance_->watchEvent<EventType::InputContextKeyEvent>(
            EventWatcherPhase::PreInputMethod,
            [this](KeyEvent &event) { compose(event); }));
        handlers_.push_back(instance_->watchEvent<EventType::InputContextKeyEvent>(
            EventWatcherPhase::PostInputMethod,
            [this](KeyEvent &event) { trigger(event); }));
        for (auto type : {EventType::InputContextFocusOut, EventType::InputContextReset,
                          EventType::InputContextSwitchInputMethod}) {
            handlers_.push_back(instance_->watchEvent(type, EventWatcherPhase::PreInputMethod,
                [this](Event &event) {
                    clear(static_cast<InputContextEvent &>(event).inputContext());
                }));
        }
        handlers_.push_back(instance_->watchEvent<EventType::InputContextCapabilityChanged>(
            EventWatcherPhase::PreInputMethod, [this](CapabilityChangedEvent &event) {
                if (unavailable(event.inputContext()))
                    clear(event.inputContext());
            }));
    }

    void reloadConfig() override {
        RawConfig config;
        readAsIni(config, StandardPathsType::PkgConfig, configPath);
        const auto *trigger = config.valueByPath("General/TriggerKey");
        inlineSettings_.trigger = trigger && validTrigger(*trigger) ? trigger->front() : ':';
        const auto enabled = [&config](const char *path) {
            const auto *value = config.valueByPath(path);
            return !value || (*value != "False" && *value != "false" && *value != "0");
        };
        inlineSettings_.excludeTerminals = enabled("General/ExcludeTerminals");
        inlineSettings_.excludeIDEs = enabled("General/ExcludeIDEs");
        inlineSettings_.excludeAgents = enabled("General/ExcludeAgents");
        inlineSettings_.excludedApps.clear();
        if (auto apps = config.get("ExcludedApps")) {
            for (const auto &index : apps->subItems()) {
                auto id = applicationId(apps->get(index)->value());
                if (!id.empty())
                    inlineSettings_.excludedApps.push_back(std::move(id));
            }
        }
        snippets_.clear();
        if (auto snippets = config.get("Snippets")) {
            for (const auto &name : snippets->subItems())
                snippets_.emplace(name, snippets->get(name)->value());
        }
    }

    void accept(InputContext *context, const std::string &text) {
        if (!context->hasFocus() || unavailable(context)) {
            clear(context);
            return;
        }
        clear(context);
        context->commitString(text);
    }

private:
    class Candidate : public CandidateWord {
    public:
        Candidate(Slimoji &picker, const Entry &entry, char delimiter)
            : CandidateWord(Text(preview(entry.text))), picker_(picker), text_(entry.text) {
            setComment(Text(delimiter + entry.name));
        }

        void select(InputContext *context) const override {
            // Clearing the panel can release this candidate.
            auto text = text_;
            picker_.accept(context, text);
        }

    private:
        static std::string preview(const std::string &text) {
            auto end = text.find_first_of("\r\n");
            auto length = utf8::length(text);
            if (length > 40)
                end = std::min(end, static_cast<size_t>(utf8::ncharByteLength(text.c_str(), 40)));
            return end == std::string::npos ? text : text.substr(0, end) + "…";
        }

        Slimoji &picker_;
        std::string text_;
    };

    class NavigationHint final : public CandidateWord {
    public:
        NavigationHint() { setComment(Text("↑↓ Navigate · ↵ Insert")); }

        // Fcitx renders its auxiliary text above the list, so a display-only
        // row is used for the footer. Clicking it must leave the picker open.
        void select(InputContext *) const override {}
    };

    Rows search(const std::string &query) {
        Rows rows;
        for (const auto &entry : find(query, maxResults))
            rows.emplace_back(entry.name, entry.text);
        return rows;
    }

    Rows snippets() const {
        Rows rows;
        for (const auto &[name, text] : snippets_)
            rows.emplace_back(name, text);
        return rows;
    }

    std::string saveSnippet(const std::string &oldName, const std::string &requestedName,
                            const std::string &text) {
        const auto name = searchKey(requestedName);
        if (name.empty() || name.size() > maxQuery ||
            !std::ranges::all_of(name, [](unsigned char ch) { return queryCharacter(ch); }))
            return "Use 1–64 letters, numbers, hyphens, underscores, or plus signs.";
        if (text.empty() || text.size() > 65536)
            return "Enter text of up to 64 KiB.";
        if (!oldName.empty() && !snippets_.contains(oldName))
            return "This shortcut no longer exists. Refresh and try again.";
        if (name != oldName && snippets_.contains(name))
            return "A shortcut with this name already exists.";
        auto updated = snippets_;
        updated.erase(oldName);
        updated[name] = text;
        return save(std::move(updated));
    }

    std::string deleteSnippet(const std::string &name) {
        auto updated = snippets_;
        updated.erase(name);
        return save(std::move(updated));
    }

    std::string save(std::map<std::string, std::string> updated) {
        if (!writeConfig(updated, inlineSettings_))
            return "Could not write the Fcitx configuration.";
        snippets_ = std::move(updated);
        return {};
    }

    bool writeConfig(const std::map<std::string, std::string> &snippets, const InlineSettings &settings) {
        RawConfig config;
        config.setValueByPath("General/TriggerKey", std::string(1, settings.trigger));
        config.setValueByPath("General/ExcludeTerminals", settings.excludeTerminals ? "True" : "False");
        config.setValueByPath("General/ExcludeIDEs", settings.excludeIDEs ? "True" : "False");
        config.setValueByPath("General/ExcludeAgents", settings.excludeAgents ? "True" : "False");
        for (size_t i = 0; i < settings.excludedApps.size(); ++i)
            config.setValueByPath("ExcludedApps/" + std::to_string(i), settings.excludedApps[i]);
        for (const auto &[name, text] : snippets)
            config.setValueByPath("Snippets/" + name, text);
        return safeSaveAsIni(config, StandardPathsType::PkgConfig, configPath);
    }

    std::string triggerKey() const { return std::string(1, inlineSettings_.trigger); }

    std::string setTriggerKey(const std::string &trigger) {
        return setInlinePreferences(trigger, inlineSettings_.excludeTerminals, inlineSettings_.excludeIDEs,
                                    inlineSettings_.excludeAgents, inlineSettings_.excludedApps);
    }

    std::tuple<std::string, bool, bool, bool, std::vector<std::string>> inlinePreferences() const {
        return {triggerKey(), inlineSettings_.excludeTerminals, inlineSettings_.excludeIDEs,
                inlineSettings_.excludeAgents, inlineSettings_.excludedApps};
    }

    std::string setInlinePreferences(const std::string &trigger, bool terminals, bool ides,
                                     bool agents, const std::vector<std::string> &applications) {
        if (!validTrigger(trigger))
            return "Choose one ASCII punctuation character, such as : ; / or @.";
        if (applications.size() > 100)
            return "Enter up to 100 application IDs.";

        InlineSettings updated{trigger.front(), terminals, ides, agents, {}};
        for (const auto &application : applications) {
            auto id = applicationId(application);
            if (id.empty())
                continue;
            if (id.size() > 128 || !std::ranges::all_of(id, [](unsigned char ch) {
                    return queryCharacter(ch) || ch == '.';
                }))
                return "Use application IDs such as org.kde.konsole, one per line.";
            if (std::ranges::find(updated.excludedApps, id) == updated.excludedApps.end())
                updated.excludedApps.push_back(std::move(id));
        }
        if (!writeConfig(snippets_, updated))
            return "Could not write the Fcitx configuration.";
        inlineSettings_ = std::move(updated);
        instance_->inputContextManager().foreachFocused([this](InputContext *context) {
            if (unavailable(context))
                clear(context);
            return true;
        });
        return {};
    }

    bool openInlinePicker() {
        auto *context = instance_->inputContextManager().lastFocusedInputContext();
        if (!canStart(context))
            return false;
        start(context, {});
        return true;
    }

    FCITX_OBJECT_VTABLE_METHOD(search, "Search", "s", "a(ss)");
    FCITX_OBJECT_VTABLE_METHOD(snippets, "Snippets", "", "a(ss)");
    FCITX_OBJECT_VTABLE_METHOD(saveSnippet, "SaveSnippet", "sss", "s");
    FCITX_OBJECT_VTABLE_METHOD(deleteSnippet, "DeleteSnippet", "s", "s");
    FCITX_OBJECT_VTABLE_METHOD(triggerKey, "TriggerKey", "", "s");
    FCITX_OBJECT_VTABLE_METHOD(setTriggerKey, "SetTriggerKey", "s", "s");
    FCITX_OBJECT_VTABLE_METHOD(inlinePreferences, "InlinePreferences", "", "sbbbas");
    FCITX_OBJECT_VTABLE_METHOD(setInlinePreferences, "SetInlinePreferences", "sbbbas", "s");
    FCITX_OBJECT_VTABLE_METHOD(openInlinePicker, "OpenInlinePicker", "", "b");

    void loadCatalog() {
        if (catalog_.empty()) {
            if (auto *module = instance_->addonManager().addon("emoji", true)) {
                module->call<IEmoji::prefix>("en", "", true,
                    [this](const std::string &label, const auto &values) {
                        for (const auto &value : values)
                            catalog_.push_back({searchKey(label), value});
                        return true;
                    });
            }
        }
    }

    const std::string *exactMatch(const std::string &name) {
        if (name.empty())
            return nullptr;
        if (const auto custom = snippets_.find(name); custom != snippets_.end())
            return &custom->second;
        if (const auto entry = std::ranges::find(common, name, &Entry::name); entry != common.end())
            return &entry->text;
        loadCatalog();
        if (const auto entry = std::ranges::find(catalog_, name, &Entry::name); entry != catalog_.end())
            return &entry->text;
        const auto related = std::ranges::find(relatedEmoji, name, &Entry::name);
        return related == std::end(relatedEmoji) ? nullptr : &related->text;
    }

    std::vector<Entry> find(const std::string &query, size_t limit) {
        if (query.size() > maxQuery * 4)
            return {};
        loadCatalog();

        const auto key = searchKey(query);
        const auto wordPrefix = "-" + key;
        std::array<std::vector<const Entry *>, static_cast<size_t>(SearchRank::None)> ranked;
        std::vector<Entry> custom;
        custom.reserve(snippets_.size());
        for (const auto &[name, text] : snippets_)
            custom.push_back({name, text});
        auto add = [&](const Entry &entry, SearchRank rank) {
            if (rank != SearchRank::None)
                ranked[static_cast<size_t>(rank)].push_back(&entry);
        };
        auto addName = [&](const Entry &entry) {
            auto rank = nameRank(entry.name, key, wordPrefix);
            if (entry.text == query)
                rank = std::min(rank, SearchRank::ExactText);
            add(entry, std::min(rank, keywordRank(entry.keywords, key)));
        };
        for (const auto &entry : custom)
            addName(entry);
        for (const auto &entry : common)
            addName(entry);
        for (const auto &entry : catalog_)
            addName(entry);
        if (!key.empty()) {
            for (const auto &entry : relatedEmoji)
                addName(entry);
        }

        std::vector<Entry> output;
        std::set<std::string_view> seen;
        for (const auto &bucket : ranked) {
            for (const auto *entry : bucket) {
                if (!seen.insert(entry->text).second)
                    continue;
                output.push_back(*entry);
                if (output.size() == limit)
                    return output;
            }
        }
        return output;
    }

    bool unavailable(InputContext *context) const {
        const auto flags = context->capabilityFlags();
        if (flags.testAny(CapabilityFlag::PasswordOrSensitive) ||
            (inlineSettings_.excludeTerminals && flags.test(CapabilityFlag::Terminal)))
            return true;

        const auto id = applicationId(context->program());
        if (id.empty())
            return false;
        const auto shortId = shortApplicationId(id);
        const auto matches = [&](std::string_view value) {
            return value == id || value == shortId || (id == shortId && shortApplicationId(value) == id);
        };
        auto ideId = shortId;
        if (ideId.starts_with("jetbrains-"))
            ideId.remove_prefix(std::string_view("jetbrains-").size());
        return (inlineSettings_.excludeTerminals && std::ranges::any_of(terminalApps, matches)) ||
               (inlineSettings_.excludeIDEs && std::ranges::find(ideApps, ideId) != std::end(ideApps)) ||
               (inlineSettings_.excludeAgents && std::ranges::any_of(agentApps, matches)) ||
               std::ranges::any_of(inlineSettings_.excludedApps, matches);
    }

    static bool atBoundary(InputContext *context) {
        const auto &surrounding = context->surroundingText();
        if (!surrounding.isValid() || surrounding.cursor() != surrounding.anchor() ||
            surrounding.cursor() == 0)
            return true;
        const auto &text = surrounding.text();
        if (surrounding.cursor() > utf8::length(text))
            return true;
        const auto previous = utf8::ncharByteLength(text.c_str(), surrounding.cursor() - 1);
        return std::string_view(" \t\r\n([{<\"'").find(text[previous]) != std::string_view::npos;
    }

    bool canStart(InputContext *context) {
        return context && context->hasFocus() && !unavailable(context) &&
               !context->propertyFor(&state_)->active && context->inputPanel().empty();
    }

    void start(InputContext *context, std::string prefix) {
        auto *composition = context->propertyFor(&state_);
        composition->active = true;
        composition->delimiter = inlineSettings_.trigger;
        composition->prefix = std::move(prefix);
        update(context, *composition);
    }

    void trigger(KeyEvent &event) {
        auto *context = event.inputContext();
        const auto key = event.rawKey();
        if (event.filtered() || event.isRelease() ||
            Key::keySymToUnicode(key.sym()) != static_cast<unsigned char>(inlineSettings_.trigger) ||
            key.states().testAny(KeyStates(KeyState::Ctrl_Alt) | KeyState::Super) ||
            !canStart(context) || !instance_->inputMethod(context).starts_with("keyboard-") ||
            !atBoundary(context))
            return;

        start(context, triggerKey());
        event.filterAndAccept();
    }

    void compose(KeyEvent &event) {
        auto *context = event.inputContext();
        auto *composition = context->propertyFor(&state_);
        if (!composition->active || event.isRelease())
            return;
        if (unavailable(context)) {
            clear(context);
            return;
        }
        const auto key = event.rawKey();
        if (key.isModifier())
            return;
        auto panel = context->inputPanel().candidateList();
        auto *list = dynamic_cast<CommonCandidateList *>(panel.get());
        const int matchCount = list ? list->size() - 1 : 0;
        const auto symbol = key.sym();
        const bool modified = key.states().testAny(KeyStates(KeyState::Ctrl_Alt) | KeyState::Super);

        if (!modified && (symbol == FcitxKey_Up || symbol == FcitxKey_Down) && matchCount > 0) {
            const int step = symbol == FcitxKey_Up ? -1 : 1;
            list->setGlobalCursorIndex((list->cursorIndex() + step + matchCount) % matchCount);
            context->updateUserInterface(UserInterfaceComponent::InputPanel);
        } else if (!modified && (symbol == FcitxKey_Return || symbol == FcitxKey_KP_Enter ||
                                 symbol == FcitxKey_Tab) && matchCount > 0) {
            const int selected = list->cursorIndex();
            if (selected >= 0 && selected < matchCount)
                list->candidate(selected).select(context);
        } else if (!modified && symbol == FcitxKey_BackSpace) {
            if (composition->query.empty()) {
                clear(context);
            } else {
                composition->query.pop_back();
                update(context, *composition);
            }
        } else if (!modified && symbol == FcitxKey_Escape) {
            accept(context, composition->prefix + composition->query);
        } else if (!modified &&
                   Key::keySymToUnicode(symbol) ==
                       static_cast<unsigned char>(composition->delimiter)) {
            if (const auto *text = exactMatch(searchKey(composition->query)))
                accept(context, *text);
            else
                accept(context, composition->prefix + composition->query + composition->delimiter);
        } else if (const auto character = Key::keySymToUnicode(symbol);
                   !modified && queryCharacter(character) && composition->query.size() < maxQuery) {
            composition->query += static_cast<char>(character);
            update(context, *composition);
        } else {
            accept(context, composition->prefix + composition->query);
            return;
        }
        event.filterAndAccept();
    }

    void clear(InputContext *context) {
        auto *composition = context->propertyFor(&state_);
        if (!composition->active)
            return;
        composition->active = false;
        composition->prefix.clear();
        composition->query.clear();
        context->inputPanel().reset();
        context->updatePreedit();
        context->updateUserInterface(UserInterfaceComponent::InputPanel);
    }

    void update(InputContext *context, const Composition &composition) {
        auto &panel = context->inputPanel();
        panel.reset();
        const auto typed = composition.prefix + composition.query;
        Text preedit(typed, TextFormatFlag::Underline);
        preedit.setCursor(typed.size());
        const bool clientPreedit = context->capabilityFlags().test(CapabilityFlag::Preedit);
        if (clientPreedit)
            panel.setClientPreedit(preedit);
        else
            panel.setPreedit(preedit);

        Text heading("⌕  ");
        if (composition.query.empty())
            heading.append("Search emoji and snippets");
        else if (clientPreedit)
            heading.append(typed, TextFormatFlag::Bold);
        panel.setAuxUp(heading);
        if (!composition.query.empty() || composition.prefix.empty()) {
            auto results = find(composition.query, inlineResults);
            if (!results.empty()) {
                auto list = std::make_unique<CommonCandidateList>();
                list->setPageSize(inlineResults + 1);
                list->setLayoutHint(CandidateLayoutHint::Vertical);
                for (const auto &entry : results)
                    list->append<Candidate>(*this, entry, composition.delimiter);
                list->append<NavigationHint>();
                list->setGlobalCursorIndex(0);
                panel.setCandidateList(std::move(list));
            } else {
                panel.setAuxDown(Text("No matching results"));
            }
        }
        context->updatePreedit();
        context->updateUserInterface(UserInterfaceComponent::InputPanel);
    }

    Instance *instance_;
    InlineSettings inlineSettings_;
    SimpleInputContextPropertyFactory<Composition> state_;
    std::map<std::string, std::string> snippets_;
    std::vector<Entry> catalog_;
    std::vector<std::unique_ptr<HandlerTableEntry<EventHandler>>> handlers_;
};

class Factory : public AddonFactory {
    AddonInstance *create(AddonManager *manager) override {
        return new Slimoji(manager->instance());
    }
};

} // namespace

FCITX_ADDON_FACTORY(Factory)
