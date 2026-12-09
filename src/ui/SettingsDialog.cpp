#include "SettingsDialog.h"
#include "../app/HotkeyParser.h"
#include "../db/Database.h"
#include "../util/AutoStart.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

SettingsDialog::SettingsDialog(Database *db, QWidget *parent)
    : QDialog(parent)
    , m_db(db)
{
    setWindowTitle(QStringLiteral("ClipManager Settings"));
    setModal(true);
    setMinimumWidth(460);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(16);
    auto *intro = new QLabel(QStringLiteral("Choose how ClipManager captures and restores your clipboard."), this);
    intro->setWordWrap(true);
    root->addWidget(intro);

    auto *history = new QGroupBox(QStringLiteral("History and shortcuts"), this);
    auto *form = new QFormLayout(history);
    form->setSpacing(10);
    m_maxItems = new QSpinBox(this);
    m_maxItems->setObjectName(QStringLiteral("historyLimit"));
    m_maxItems->setRange(10, 1000);
    m_maxItems->setSingleStep(10);
    m_maxItems->setSuffix(QStringLiteral(" items"));
    form->addRow(QStringLiteral("History &limit"), m_maxItems);
    auto *retention = new QLabel(QStringLiteral("Oldest unpinned items are removed when the limit is reached. Pinned items stay saved."), this);
    retention->setWordWrap(true);
    form->addRow(retention);

    m_hotkey = new QLineEdit(this);
    m_hotkey->setObjectName(QStringLiteral("toggleShortcut"));
    m_hotkey->setPlaceholderText(QStringLiteral("Ctrl+Alt+V"));
    form->addRow(QStringLiteral("&Open history"), m_hotkey);
    auto *shortcutHelp = new QLabel(QStringLiteral("Use a shortcut such as Ctrl+Alt+V, or a function key such as F6."), this);
    shortcutHelp->setWordWrap(true);
    form->addRow(shortcutHelp);

    m_pasteOnEnter = new QCheckBox(QStringLiteral("&Paste when I press Enter"), this);
    form->addRow(m_pasteOnEnter);
    auto *pasteHelp = new QLabel(QStringLiteral("When off, Enter copies the item so you can paste it yourself. Clicking an item still pastes it."), this);
    pasteHelp->setWordWrap(true);
    form->addRow(pasteHelp);
    root->addWidget(history);

    auto *startup = new QGroupBox(QStringLiteral("Startup"), this);
    auto *startupLayout = new QVBoxLayout(startup);
    startupLayout->setSpacing(10);
    m_startOnBoot = new QCheckBox(QStringLiteral("Start ClipManager when I &sign in"), this);
    startupLayout->addWidget(m_startOnBoot);
    m_startHidden = new QCheckBox(QStringLiteral("Start &hidden in the system tray"), this);
    startupLayout->addWidget(m_startHidden);
    root->addWidget(startup);

    auto *privacy = new QLabel(QStringLiteral("Clipboard history is stored on this device. Pause monitoring from the tray menu before copying sensitive content."), this);
    privacy->setWordWrap(true);
    root->addWidget(privacy);
    m_error = new QLabel(this);
    m_error->setObjectName(QStringLiteral("settingsError"));
    m_error->setWordWrap(true);
    m_error->hide();
    root->addWidget(m_error);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Save"));
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        Hotkey hk;
        if (!HotkeyParser::parse(m_hotkey->text().trimmed(), &hk)
            || (hk.modifiers == Qt::NoModifier && (hk.key < Qt::Key_F1 || hk.key > Qt::Key_F35))) {
            showError(QStringLiteral("Shortcut not saved. Use Ctrl+Alt+V or a function key such as F6."));
            m_hotkey->setFocus();
            m_hotkey->selectAll();
            return;
        }
        m_error->hide();
        if (!save())
            return;
        accept();
        emit settingsApplied();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);

    load();
}

void SettingsDialog::load()
{
    m_maxItems->setValue(m_db ? m_db->setting(QStringLiteral("max_items"), QStringLiteral("100")).toInt() : 100);
    const QString hotkey = m_db ? m_db->setting(QStringLiteral("hotkey")) : QString();
    m_hotkey->setText(hotkey.isEmpty() ? HotkeyParser::defaultHotkey().toString() : hotkey);
    m_pasteOnEnter->setChecked(m_db ? m_db->setting(QStringLiteral("paste_on_enter"), QStringLiteral("1")) == QLatin1String("1") : true);
    m_startHidden->setChecked(m_db ? m_db->setting(QStringLiteral("start_hidden"), QStringLiteral("1")) == QLatin1String("1") : true);
    m_startOnBoot->setChecked(m_db ? m_db->setting(QStringLiteral("start_on_boot"), QStringLiteral("1")) == QLatin1String("1") : true);
}

bool SettingsDialog::save()
{
    if (!m_db)
        return false;

    const bool startOnBoot = m_startOnBoot->isChecked();
    if (!AutoStart::setEnabled(startOnBoot)) {
        showError(QStringLiteral("Settings not saved. ClipManager could not update your sign-in startup setting."));
        return false;
    }

    const bool saved = m_db->setSetting(QStringLiteral("max_items"), QString::number(m_maxItems->value()))
        && m_db->setSetting(QStringLiteral("hotkey"), m_hotkey->text().trimmed())
        && m_db->setSetting(QStringLiteral("paste_on_enter"), m_pasteOnEnter->isChecked() ? QStringLiteral("1") : QStringLiteral("0"))
        && m_db->setSetting(QStringLiteral("start_hidden"), m_startHidden->isChecked() ? QStringLiteral("1") : QStringLiteral("0"))
        && m_db->setSetting(QStringLiteral("start_on_boot"), startOnBoot ? QStringLiteral("1") : QStringLiteral("0"));
    if (!saved) {
        showError(QStringLiteral("Some settings could not be saved. Check that the history database is writable, then try again."));
        return false;
    }

    const int pins = m_db->pinnedCount();
    if (pins > m_db->maxItems()) {
        QMessageBox::warning(this, QStringLiteral("Pinned items exceed history size"),
                             QStringLiteral("Pinned items (%1) exceed the max history size (%2).\n"
                                            "Pinned items are never evicted, so the total history "
                                            "may keep growing beyond %2.")
                                 .arg(pins)
                                 .arg(m_db->maxItems()));
    }
    return true;
}

void SettingsDialog::showError(const QString &message)
{
    m_error->setText(message);
    m_error->setAccessibleName(message);
    m_error->show();
}
