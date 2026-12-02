#pragma once

#include "addon-client.h"

#include <QDialog>
#include <QKeySequence>

class QAction;
class QCheckBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QKeySequenceEdit;
class QPlainTextEdit;
class QPushButton;

namespace slimoji {

class PreferencesDialog : public QDialog {
public:
    PreferencesDialog(QWidget *parent, const AddonClient &addon, QAction &pickerAction,
                      const QKeySequence &defaultShortcut, const QString &trigger);

    QString savedTrigger() const;

private:
    void setInlinePreferences(const InlinePreferences &preferences);
    void restoreDefaults();
    void save();
    bool setPickerShortcut(const QKeySequence &shortcut);
    void reportError(const QString &message);

    const AddonClient &addon_;
    QAction &pickerAction_;
    QKeySequence defaultShortcut_;
    bool inlineAvailable_ = false;
    QString savedTrigger_;
    QLineEdit *trigger_;
    QLabel *triggerHelp_;
    QKeySequenceEdit *keys_;
    QGroupBox *exclusions_;
    QCheckBox *terminals_;
    QCheckBox *ides_;
    QCheckBox *agents_;
    QPlainTextEdit *apps_;
    QPushButton *saveButton_;
    QLabel *error_;
};

} // namespace slimoji
