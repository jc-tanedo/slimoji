#include "addon-client.h"
#include "preferences-dialog.h"

#include <KDBusService>
#include <KGlobalAccel>
#include <KWindowSystem>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFontDatabase>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QStyledItemDelegate>
#include <QSystemTrayIcon>
#include <QToolButton>
#include <QTextBoundaryFinder>
#include <QTimer>
#include <utility>

namespace {

const QKeySequence defaultPickerShortcut(Qt::CTRL | Qt::ALT | Qt::Key_E);

enum ResultRole {
    ResultTextRole = Qt::UserRole,
    ResultNameRole,
    ResultShortcutRole,
    ResultGlyphRole,
};

class ResultDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        const bool hasPreview = index.data(ResultGlyphRole).toString().isEmpty();
        return {0, qMax(42, option.fontMetrics.height() * (hasPreview ? 2 : 1) +
                                (hasPreview ? 16 : 12))};
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const auto row = option.rect.adjusted(1, 1, -1, -1);
        const auto textColor = option.palette.color(QPalette::Text);
        const auto accent = option.palette.color(QPalette::Highlight);
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        if (selected || option.state.testFlag(QStyle::State_MouseOver)) {
            auto fill = accent;
            fill.setAlpha(selected ? 39 : 16);
            auto edge = accent;
            edge.setAlpha(selected ? 110 : 0);
            painter->setPen(edge);
            painter->setBrush(fill);
            painter->drawRoundedRect(row, 7, 7);
        }

        const QRect glyphRect(row.left() + 10, row.center().y() - 13, 28, 27);
        const auto glyph = index.data(ResultGlyphRole).toString();
        painter->setPen(textColor);
        if (glyph.isEmpty()) {
            const auto icon = QIcon::fromTheme("text-plain");
            if (icon.isNull())
                painter->drawText(glyphRect, Qt::AlignCenter, "Aa");
            else
                icon.paint(painter, glyphRect.adjusted(4, 4, -4, -4));
        } else {
            auto emojiFont = option.font;
            emojiFont.setPixelSize(22);
            painter->setFont(emojiFont);
            painter->drawText(glyphRect, Qt::AlignCenter, glyph);
        }

        const auto shortcut = index.data(ResultShortcutRole).toString();
        auto shortcutFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        if (option.font.pointSizeF() > 0)
            shortcutFont.setPointSizeF(qMax(8.0, option.font.pointSizeF() - 1.0));
        painter->setFont(shortcutFont);
        const int shortcutWidth = qMin(row.width() / 3, painter->fontMetrics().horizontalAdvance(shortcut) + 5);
        const QRect shortcutRect(row.right() - shortcutWidth - 12, row.top(), shortcutWidth, row.height());
        auto muted = textColor;
        muted.setAlpha(170);
        painter->setPen(muted);
        painter->drawText(shortcutRect, Qt::AlignRight | Qt::AlignVCenter,
                          painter->fontMetrics().elidedText(shortcut, Qt::ElideRight, shortcutWidth));

        const int textLeft = row.left() + 48;
        const QRect titleRect(textLeft, row.top(), qMax(0, shortcutRect.left() - textLeft - 14),
                              row.height());
        auto titleFont = option.font;
        titleFont.setWeight(selected ? QFont::DemiBold : QFont::Medium);
        painter->setFont(titleFont);
        painter->setPen(textColor);
        const auto title = painter->fontMetrics().elidedText(
            index.data(Qt::DisplayRole).toString(), Qt::ElideRight, titleRect.width());
        if (!glyph.isEmpty()) {
            painter->drawText(titleRect, Qt::AlignVCenter, title);
        } else {
            painter->drawText(titleRect.adjusted(0, 7, 0, 0), Qt::AlignTop, title);
            painter->setFont(option.font);
            painter->setPen(muted);
            painter->drawText(titleRect.adjusted(0, 0, 0, -7), Qt::AlignBottom,
                              painter->fontMetrics().elidedText(
                                  index.data(ResultTextRole).toString().simplified(),
                                  Qt::ElideRight, titleRect.width()));
        }
        painter->restore();
    }
};

class Picker : public QWidget {
public:
    Picker() {
        setWindowTitle("Slimoji");
        setObjectName("commandMenu");
        resize(580, 460);
        setMinimumSize(400, 320);
        buildCommandMenu();

        trayMenu_.addAction("Open Slimoji", this, [this] { showPicker(); });
        trayMenu_.addAction("Preferences…", this, [this] { openPreferences(); });
        trayMenu_.addSeparator();
        trayMenu_.addAction("Quit", qApp, &QApplication::quit);
        tray_.setIcon(QApplication::windowIcon());
        tray_.setToolTip("Slimoji");
        tray_.setContextMenu(&trayMenu_);
        connect(&tray_, &QSystemTrayIcon::activated, this, [this](auto reason) {
            if (reason == QSystemTrayIcon::Trigger)
                showPicker();
        });
        tray_.show();

        pickerAction_.setObjectName("OpenPicker");
        pickerAction_.setProperty("componentName", QApplication::desktopFileName());
        pickerAction_.setText("Open Slimoji");
        connect(&pickerAction_, &QAction::triggered, this, &Picker::openFromShortcut);
        auto *accelerator = KGlobalAccel::self();
        accelerator->setDefaultShortcut(&pickerAction_, {defaultPickerShortcut});
        accelerator->setShortcut(&pickerAction_, {defaultPickerShortcut});

        QTimer::singleShot(0, this, [this] {
            refreshTriggerKey();
            refreshCurrent();
            query_->setFocus();
        });
    }

    void showPicker() {
        if (auto *dialog = QApplication::activeModalWidget()) {
            KWindowSystem::activateWindow(dialog->windowHandle());
            return;
        }
        showNormal();
        if (savedScope_->isChecked())
            setSavedScope(false);
        query_->setFocus();
        query_->selectAll();
        KWindowSystem::activateWindow(windowHandle());
    }

protected:
    void closeEvent(QCloseEvent *event) override {
        if (QSystemTrayIcon::isSystemTrayAvailable()) {
            hide();
            event->ignore();
        } else {
            QWidget::closeEvent(event);
        }
    }

private:
    void openFromShortcut() {
        if (QApplication::activeModalWidget() || openingInline_)
            return;
        if (isActiveWindow()) {
            showPicker();
            return;
        }
        openingInline_ = true;
        addon_.openInlinePicker(this, [this](bool opened) {
            openingInline_ = false;
            if (!opened && !QApplication::activeModalWidget())
                showPicker();
        });
    }

    void refreshTriggerKey() {
        const auto requestId = ++triggerRequestId_;
        addon_.triggerKey(this, [this, requestId](const QString &trigger) {
            if (requestId != triggerRequestId_ || trigger.isEmpty() || trigger == triggerKey_)
                return;
            triggerKey_ = trigger;
            refreshCurrent();
        });
    }

    void openPreferences() {
        if (QApplication::activeModalWidget())
            return;
        slimoji::PreferencesDialog dialog(this, addon_, pickerAction_, defaultPickerShortcut, triggerKey_);
        if (dialog.exec() == QDialog::Accepted) {
            ++triggerRequestId_;
            triggerKey_ = dialog.savedTrigger();
            if (isVisible())
                refreshCurrent();
        }
    }

    QToolButton *toolButton(const QString &label, const QString &icon, QWidget *parent) {
        auto *button = new QToolButton(parent);
        button->setObjectName("menuTool");
        button->setText(label);
        button->setAccessibleName(label);
        button->setToolTip(label);
        button->setIcon(QIcon::fromTheme(icon));
        button->setToolButtonStyle(button->icon().isNull() ? Qt::ToolButtonTextOnly
                                                           : Qt::ToolButtonIconOnly);
        return button;
    }

    void buildCommandMenu() {
        setStyleSheet(R"(
            QWidget#commandMenu { background: palette(base); }
            QFrame#searchHeader { border-bottom: 1px solid palette(mid); }
            QLineEdit#commandSearch {
                border: none; background: transparent; padding: 4px;
                min-height: 46px; font-size: 15px;
            }
            QPushButton#scopeButton, QToolButton#menuTool {
                border: 1px solid transparent; border-radius: 6px;
                background: transparent; padding: 5px 8px;
            }
            QPushButton#scopeButton:checked, QPushButton#scopeButton:hover,
            QToolButton#menuTool:hover {
                background: palette(alternate-base); border-color: palette(mid);
            }
            QPushButton#scopeButton:focus, QToolButton#menuTool:focus,
            QPushButton#commandAction:focus, QPushButton#escapeButton:focus {
                border-color: palette(highlight);
            }
            QLabel#sectionLabel, QLabel#keyHint { color: palette(placeholder-text); }
            QLabel#sectionLabel { font-weight: 600; }
            QListWidget#commandResults { border: none; background: transparent; outline: none; }
            QListWidget#commandResults QScrollBar:vertical {
                background: transparent; width: 8px; margin: 3px 0 3px 3px;
            }
            QListWidget#commandResults QScrollBar::handle:vertical {
                background: palette(mid); border-radius: 2px; min-height: 24px;
            }
            QListWidget#commandResults QScrollBar::add-line:vertical,
            QListWidget#commandResults QScrollBar::sub-line:vertical { height: 0; }
            QListWidget#commandResults QScrollBar::add-page:vertical,
            QListWidget#commandResults QScrollBar::sub-page:vertical { background: transparent; }
            QFrame#commandFooter {
                background: palette(window); border-top: 1px solid palette(mid);
            }
            QLabel#keycap, QPushButton#escapeButton, QPushButton#commandAction {
                border: 1px solid palette(mid); border-radius: 5px;
                background: palette(base); padding: 3px 6px;
            }
            QPushButton#commandAction { padding: 5px 9px; }
            QPushButton#commandAction:hover, QPushButton#escapeButton:hover {
                background: palette(alternate-base);
            }
        )");

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);

        auto *header = new QFrame;
        header->setObjectName("searchHeader");
        auto *searchRow = new QHBoxLayout(header);
        searchRow->setContentsMargins(16, 5, 15, 5);
        query_ = new QLineEdit;
        query_->setObjectName("commandSearch");
        query_->setAccessibleName("Search emoji and snippets");
        query_->setPlaceholderText("Search emoji, symbols, and snippets");
        query_->setClearButtonEnabled(true);
        query_->setMaxLength(64);
        query_->addAction(QIcon::fromTheme("edit-find"), QLineEdit::LeadingPosition);
        searchRow->addWidget(query_, 1);
        auto *escape = new QPushButton("Esc");
        escape->setObjectName("escapeButton");
        escape->setAccessibleName("Close picker");
        escape->setToolTip("Close picker");
        searchRow->addWidget(escape);
        root->addWidget(header);

        auto *body = new QVBoxLayout;
        body->setContentsMargins(13, 10, 13, 12);
        body->setSpacing(7);
        auto *scopeRow = new QHBoxLayout;
        auto *scopeBar = new QWidget;
        auto *scopeButtons = new QHBoxLayout(scopeBar);
        scopeButtons->setContentsMargins(0, 0, 0, 0);
        scopeButtons->setSpacing(4);
        browseScope_ = new QPushButton("All items", scopeBar);
        savedScope_ = new QPushButton("My shortcuts", scopeBar);
        for (auto *button : {browseScope_, savedScope_}) {
            button->setObjectName("scopeButton");
            button->setCheckable(true);
            button->setAutoExclusive(true);
            scopeButtons->addWidget(button);
        }
        browseScope_->setChecked(true);
        scopeRow->addWidget(scopeBar);
        scopeRow->addStretch();
        addButton_ = new QPushButton("New shortcut");
        addButton_->setObjectName("commandAction");
        addButton_->setIcon(QIcon::fromTheme("list-add"));
        addButton_->hide();
        scopeRow->addWidget(addButton_);
        body->addLayout(scopeRow);

        section_ = new QLabel("Suggestions");
        section_->setObjectName("sectionLabel");
        section_->setContentsMargins(9, 4, 0, 0);
        body->addWidget(section_);
        results_ = new QListWidget;
        results_->setObjectName("commandResults");
        results_->setAccessibleName("Picker results");
        results_->setFrameShape(QFrame::NoFrame);
        results_->setMouseTracking(true);
        results_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        results_->setItemDelegate(new ResultDelegate(results_));
        empty_ = new QLabel;
        empty_->setAlignment(Qt::AlignCenter);
        empty_->setWordWrap(true);
        empty_->hide();
        body->addWidget(results_, 1);
        body->addWidget(empty_, 1);
        root->addLayout(body, 1);

        auto *footer = new QFrame;
        footer->setObjectName("commandFooter");
        auto *actions = new QHBoxLayout(footer);
        actions->setContentsMargins(15, 8, 13, 8);
        actions->setSpacing(7);
        auto *arrows = new QLabel("↑ ↓");
        arrows->setObjectName("keycap");
        auto *hint = new QLabel("Navigate");
        hint->setObjectName("keyHint");
        actions->addWidget(arrows);
        actions->addWidget(hint);
        status_ = new QLabel;
        status_->setObjectName("keyHint");
        status_->setWordWrap(true);
        actions->addWidget(status_, 1);
        auto *refresh = toolButton("Refresh", "view-refresh", footer);
        auto *preferences = toolButton("Preferences", "configure", footer);
        editButton_ = toolButton("Edit shortcut", "document-edit", footer);
        removeButton_ = toolButton("Delete shortcut", "edit-delete", footer);
        editButton_->hide();
        removeButton_->hide();
        actions->addWidget(refresh);
        actions->addWidget(preferences);
        actions->addWidget(editButton_);
        actions->addWidget(removeButton_);
        copyButton_ = new QPushButton("Copy  ↵");
        copyButton_->setObjectName("commandAction");
        copyButton_->setAccessibleName("Copy selected result");
        copyButton_->setEnabled(false);
        actions->addWidget(copyButton_);
        root->addWidget(footer);

        debounce_.setInterval(100);
        debounce_.setSingleShot(true);
        statusTimer_.setSingleShot(true);
        connect(&debounce_, &QTimer::timeout, this, [this] { refreshCurrent(); });
        connect(&statusTimer_, &QTimer::timeout, status_, &QLabel::clear);
        connect(query_, &QLineEdit::textChanged, this, [this] {
            ++searchRequestId_;
            resetPendingSelection();
            resultsPending_ = true;
            results_->clear();
            debounce_.start();
        });
        connect(query_, &QLineEdit::returnPressed, this, [this] {
            if (!resultsPending_) {
                copySelection();
                return;
            }
            copyWhenReady_ = true;
            if (debounce_.isActive())
                refreshCurrent();
        });
        connect(results_, &QListWidget::itemActivated, this, [this] { copySelection(); });
        connect(results_, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
            copyButton_->setEnabled(item != nullptr);
            editButton_->setEnabled(item != nullptr);
            removeButton_->setEnabled(item != nullptr);
        });
        connect(browseScope_, &QPushButton::clicked, this, [this] { setSavedScope(false); });
        connect(savedScope_, &QPushButton::clicked, this, [this] { setSavedScope(true); });
        connect(addButton_, &QPushButton::clicked, this, [this] { editSnippet(false); });
        connect(editButton_, &QToolButton::clicked, this, [this] { editSnippet(true); });
        connect(removeButton_, &QToolButton::clicked, this, [this] { removeSnippet(); });
        connect(copyButton_, &QPushButton::clicked, this, [this] { copySelection(); });
        connect(refresh, &QToolButton::clicked, this, [this] {
            refreshTriggerKey();
            refreshCurrent();
        });
        connect(preferences, &QToolButton::clicked, this, [this] { openPreferences(); });
        connect(escape, &QPushButton::clicked, this, &QWidget::close);
        connect(new QShortcut(Qt::Key_Escape, this), &QShortcut::activated, this, &QWidget::close);
        auto *find = new QShortcut(QKeySequence::Find, this);
        connect(find, &QShortcut::activated, this, [this] {
            query_->setFocus();
            query_->selectAll();
        });
        connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Tab), this),
                &QShortcut::activated, this, [this] { setSavedScope(!savedScope_->isChecked()); });
        auto *copy = new QShortcut(QKeySequence::Copy, results_);
        copy->setContext(Qt::WidgetShortcut);
        connect(copy, &QShortcut::activated, this, [this] { copySelection(); });
        connect(new QShortcut(Qt::Key_F2, results_), &QShortcut::activated, this, [this] {
            if (savedScope_->isChecked())
                editSnippet(true);
        });
        for (const auto key : {Qt::Key_Up, Qt::Key_Down}) {
            auto *move = new QShortcut(QKeySequence(key), query_);
            move->setContext(Qt::WidgetShortcut);
            connect(move, &QShortcut::activated, this, [this, key] {
                const int step = key == Qt::Key_Down ? 1 : -1;
                if (!resultsPending_) {
                    moveSelection(step);
                    return;
                }
                pendingSteps_ += step;
                if (debounce_.isActive())
                    refreshCurrent();
            });
        }
    }

    void setSavedScope(bool saved) {
        resetPendingSelection();
        savedScope_->setChecked(saved);
        browseScope_->setChecked(!saved);
        query_->setAccessibleName(saved ? "Search saved shortcuts" : "Search emoji and snippets");
        query_->setPlaceholderText(saved ? "Search saved shortcuts" : "Search emoji, symbols, and snippets");
        addButton_->setVisible(saved);
        editButton_->setVisible(saved);
        removeButton_->setVisible(saved);
        query_->setFocus();
        refreshCurrent();
    }

    void showEmpty(const QString &message) {
        empty_->setText(message);
        empty_->setVisible(!message.isEmpty());
        results_->setVisible(message.isEmpty());
    }

    void refreshCurrent() {
        debounce_.stop();
        statusTimer_.stop();
        status_->clear();
        const bool saved = savedScope_->isChecked();
        const auto query = query_->text().trimmed();
        section_->setText(saved ? "Saved shortcuts" : (query.isEmpty() ? "Suggestions" : "Results"));
        const auto requestId = ++searchRequestId_;
        resultsPending_ = true;
        results_->clear();
        showEmpty("Searching…");
        auto onResults = [this, requestId, saved, query](const QList<slimoji::SearchResult> &rows,
                                                        const QString &error) {
            if (requestId != searchRequestId_)
                return;
            resultsPending_ = false;
            if (error.isEmpty())
                displayResults(rows, query, saved);
            else
                showEmpty(error);
            moveSelection(pendingSteps_);
            if (copyWhenReady_)
                copySelection();
            resetPendingSelection();
        };
        if (saved)
            addon_.snippets(this, std::move(onResults));
        else
            addon_.search(this, query, std::move(onResults));
    }

    void moveSelection(int step) {
        const int total = results_->count();
        if (total && step) {
            const int next = results_->currentRow() + step % total;
            results_->setCurrentRow((next + total) % total);
        }
    }

    void resetPendingSelection() {
        pendingSteps_ = 0;
        copyWhenReady_ = false;
    }

    void displayResults(const QList<slimoji::SearchResult> &rows, const QString &query, bool saved) {
        for (const auto &[name, text] : rows) {
            const auto shortcut = triggerKey_ + name;
            if (saved && !shortcut.contains(query, Qt::CaseInsensitive) &&
                !text.contains(query, Qt::CaseInsensitive))
                continue;

            auto title = name;
            title.replace('-', ' ');
            if (!title.isEmpty())
                title[0] = title[0].toUpper();
            auto *item = new QListWidgetItem(title, results_);
            item->setData(Qt::AccessibleTextRole, shortcut + " " + text);
            item->setData(ResultNameRole, name);
            item->setData(ResultShortcutRole, shortcut);
            item->setData(ResultTextRole, text);
            const auto trimmed = text.trimmed();
            QTextBoundaryFinder boundary(QTextBoundaryFinder::Grapheme, trimmed);
            if (!trimmed.isEmpty() && boundary.toNextBoundary() == trimmed.size())
                item->setData(ResultGlyphRole, trimmed);
        }

        if (results_->count()) {
            showEmpty({});
            results_->setCurrentRow(0);
        } else {
            showEmpty(saved && query.isEmpty() ? "No saved shortcuts yet." : "No matching results.");
        }
    }

    void copySelection() {
        if (auto *item = results_->currentItem()) {
            QApplication::clipboard()->setText(item->data(ResultTextRole).toString());
            status_->setText("Copied");
            statusTimer_.start(1800);
        }
    }

    void editSnippet(bool existing) {
        auto *item = results_->currentItem();
        if (existing && !item)
            return;

        QDialog dialog(this);
        dialog.setWindowTitle(existing ? "Edit shortcut" : "Add shortcut");
        auto *layout = new QFormLayout(&dialog);
        auto *name = new QLineEdit;
        name->setMaxLength(64);
        auto *text = new QPlainTextEdit;
        text->setPlaceholderText("Emoji, symbol, or text to insert");
        layout->addRow("&Shortcut", name);
        layout->addRow("&Text", text);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
        layout->addRow(buttons);
        QString oldName;
        if (existing) {
            oldName = item->data(ResultNameRole).toString();
            name->setText(oldName);
            text->setPlainText(item->data(ResultTextRole).toString());
        }
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
            const auto error = addon_.saveSnippet(oldName, name->text().trimmed(), text->toPlainText());
            if (error.isEmpty())
                dialog.accept();
            else
                QMessageBox::warning(&dialog, "Shortcut could not be saved", error);
        });
        dialog.resize(420, 260);
        if (dialog.exec() == QDialog::Accepted)
            refreshCurrent();
    }

    void removeSnippet() {
        auto *item = results_->currentItem();
        if (!item)
            return;
        const auto name = item->data(ResultNameRole).toString();
        const auto shortcut = item->data(ResultShortcutRole).toString();
        if (QMessageBox::question(this, "Delete shortcut",
                                  "Delete " + shortcut + "?") != QMessageBox::Yes)
            return;
        const auto error = addon_.deleteSnippet(name);
        if (error.isEmpty())
            refreshCurrent();
        else
            QMessageBox::warning(this, "Shortcut could not be deleted", error);
    }

    QPushButton *browseScope_;
    QPushButton *savedScope_;
    QPushButton *addButton_;
    QPushButton *copyButton_;
    QToolButton *editButton_;
    QToolButton *removeButton_;
    QListWidget *results_;
    QLineEdit *query_;
    QLabel *section_;
    QLabel *empty_;
    QLabel *status_;
    QTimer debounce_;
    QTimer statusTimer_;
    slimoji::AddonClient addon_;
    QString triggerKey_ = ":";
    quint64 triggerRequestId_ = 0;
    quint64 searchRequestId_ = 0;
    int pendingSteps_ = 0;
    bool resultsPending_ = false;
    bool copyWhenReady_ = false;
    bool openingInline_ = false;
    QMenu trayMenu_;
    QSystemTrayIcon tray_;
    QAction pickerAction_;
};

} // namespace

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("Slimoji");
    app.setApplicationDisplayName("Slimoji");
    app.setOrganizationDomain("slimoji.org");
    app.setDesktopFileName("org.slimoji.Slimoji");
    app.setWindowIcon(QIcon::fromTheme("face-smile"));
    KDBusService service(KDBusService::Unique | KDBusService::NoExitOnFailure);
    Picker picker;
    QObject::connect(&service, &KDBusService::activateRequested, &picker, [&picker] {
        picker.showPicker();
    });
    picker.showPicker();
    return app.exec();
}
