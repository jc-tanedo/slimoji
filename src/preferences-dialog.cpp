#include "preferences-dialog.h"

#include <KGlobalAccel>

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>

namespace slimoji {

PreferencesDialog::PreferencesDialog(QWidget *parent, const AddonClient &addon, QAction &pickerAction,
                                     const QKeySequence &defaultShortcut, const QString &trigger)
    : QDialog(parent), addon_(addon), pickerAction_(pickerAction), defaultShortcut_(defaultShortcut),
      savedTrigger_(trigger) {
    setWindowTitle("Slimoji Preferences");
    auto *form = new QFormLayout(this);
    trigger_ = new QLineEdit(trigger);
    trigger_->setMaxLength(1);
    trigger_->setAttribute(Qt::WA_InputMethodEnabled, false);
    trigger_->setEnabled(false);
    form->addRow("&Trigger key", trigger_);
    triggerHelp_ = new QLabel("Loading inline preferences…");
    triggerHelp_->setWordWrap(true);
    triggerHelp_->setMinimumHeight(2 * triggerHelp_->fontMetrics().lineSpacing());
    form->addRow(triggerHelp_);

    keys_ = new QKeySequenceEdit(KGlobalAccel::self()->shortcut(&pickerAction_).value(0));
    keys_->setMaximumSequenceLength(1);
    keys_->setClearButtonEnabled(true);
    form->addRow("&Picker shortcut", keys_);
    auto *keyHelp = new QLabel("Opens suggestions in the focused text field, or opens the picker window.");
    keyHelp->setWordWrap(true);
    form->addRow(keyHelp);

    exclusions_ = new QGroupBox("Inline exclusions");
    auto *exclusionLayout = new QVBoxLayout(exclusions_);
    terminals_ = new QCheckBox("Terminal apps and fields");
    ides_ = new QCheckBox("IDEs and code editors");
    agents_ = new QCheckBox("AI agent apps and harnesses");
    terminals_->setToolTip("Includes Konsole, Kitty, and other known terminals.");
    ides_->setToolTip("Includes VS Code, JetBrains IDEs, Cursor, and Zed.");
    agents_->setToolTip("Includes ChatGPT/Codex, Claude, and OpenCode.");
    exclusionLayout->addWidget(terminals_);
    exclusionLayout->addWidget(ides_);
    exclusionLayout->addWidget(agents_);
    auto *appsLabel = new QLabel("Additional &application IDs");
    apps_ = new QPlainTextEdit;
    apps_->setPlaceholderText("One per line, for example org.kde.konsole");
    apps_->setAccessibleName("Additional excluded application IDs");
    apps_->setTabChangesFocus(true);
    apps_->setMaximumHeight(apps_->fontMetrics().lineSpacing() * 4 + 12);
    appsLabel->setBuddy(apps_);
    exclusionLayout->addWidget(appsLabel);
    exclusionLayout->addWidget(apps_);
    setInlinePreferences(InlinePreferences{});
    trigger_->setText(trigger);
    exclusions_->setEnabled(false);
    form->addRow(exclusions_);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel |
                                         QDialogButtonBox::RestoreDefaults);
    form->addRow(buttons);
    saveButton_ = buttons->button(QDialogButtonBox::Save);
    saveButton_->setEnabled(false);
    error_ = new QLabel;
    error_->setWordWrap(true);
    error_->hide();
    form->addRow(error_);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked,
            this, &PreferencesDialog::restoreDefaults);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, this, &PreferencesDialog::save);

    addon_.preferences(this, [this](const auto &preferences) {
        inlineAvailable_ = preferences.has_value();
        if (preferences) {
            setInlinePreferences(*preferences);
            savedTrigger_ = preferences->trigger;
        }
        trigger_->setEnabled(inlineAvailable_);
        triggerHelp_->setText(inlineAvailable_
            ? "Type a punctuation character to start or finish an inline shortcut."
            : "Start Fcitx with the updated Slimoji addon to edit inline preferences.");
        exclusions_->setEnabled(inlineAvailable_);
        saveButton_->setEnabled(true);
    });
    resize(430, sizeHint().height());
}

void PreferencesDialog::setInlinePreferences(const InlinePreferences &preferences) {
    trigger_->setText(preferences.trigger);
    terminals_->setChecked(preferences.excludeTerminals);
    ides_->setChecked(preferences.excludeIDEs);
    agents_->setChecked(preferences.excludeAgents);
    apps_->setPlainText(preferences.excludedApps.join('\n'));
}

void PreferencesDialog::restoreDefaults() {
    if (inlineAvailable_)
        setInlinePreferences(InlinePreferences{});
    keys_->setKeySequence(defaultShortcut_);
}

QString PreferencesDialog::savedTrigger() const {
    return savedTrigger_;
}

bool PreferencesDialog::setPickerShortcut(const QKeySequence &shortcut) {
    auto *accelerator = KGlobalAccel::self();
    const auto shortcuts = shortcut.isEmpty() ? QList<QKeySequence>() : QList{shortcut};
    return accelerator->setShortcut(&pickerAction_, shortcuts, KGlobalAccel::NoAutoloading) &&
           accelerator->shortcut(&pickerAction_) == shortcuts;
}

void PreferencesDialog::reportError(const QString &message) {
    error_->setText(message);
    error_->show();
}

void PreferencesDialog::save() {
    const auto requested = keys_->keySequence();
    const auto previous = KGlobalAccel::self()->shortcut(&pickerAction_).value(0);
    if (!requested.isEmpty() &&
        !(requested[0].keyboardModifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
        reportError("Include Ctrl, Alt, or Meta in the picker shortcut.");
        return;
    }

    if (requested != previous) {
        if (!requested.isEmpty() &&
            !KGlobalAccel::isGlobalShortcutAvailable(requested, QApplication::desktopFileName())) {
            reportError("KDE is already using that shortcut. Choose another.");
            return;
        }
        if (!setPickerShortcut(requested)) {
            setPickerShortcut(previous);
            reportError("KDE could not register the picker shortcut.");
            return;
        }
    }

    if (inlineAvailable_) {
        const InlinePreferences preferences{trigger_->text(), terminals_->isChecked(), ides_->isChecked(),
            agents_->isChecked(), apps_->toPlainText().split('\n', Qt::SkipEmptyParts)};
        auto error = addon_.savePreferences(preferences);
        if (!error.isEmpty()) {
            if (requested != previous && !setPickerShortcut(previous))
                error += " KDE could not restore the previous picker shortcut.";
            reportError(error);
            return;
        }
        savedTrigger_ = preferences.trigger;
    }
    accept();
}

} // namespace slimoji
