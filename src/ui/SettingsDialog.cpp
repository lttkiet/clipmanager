#include "SettingsDialog.h"
#include "../app/HotkeyParser.h"
#include "../db/Database.h"
#include "../util/AutoStart.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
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
    setMinimumWidth(360);

    auto *root = new QVBoxLayout(this);

    auto *form = new QFormLayout;
    m_maxItems = new QSpinBox(this);
    m_maxItems->setRange(10, 1000);
    m_maxItems->setSingleStep(10);
    form->addRow(QStringLiteral("Max history items"), m_maxItems);

    m_hotkey = new QLineEdit(this);
    m_hotkey->setPlaceholderText(QStringLiteral("Ctrl+Alt+V"));
    form->addRow(QStringLiteral("Toggle shortcut"), m_hotkey);

    m_pasteOnEnter = new QCheckBox(QStringLiteral("Paste on Enter (simulate Ctrl+V)"), this);
    form->addRow(QString(), m_pasteOnEnter);

    m_startHidden = new QCheckBox(QStringLiteral("Start hidden in system tray"), this);
    form->addRow(QString(), m_startHidden);

    m_startOnBoot = new QCheckBox(QStringLiteral("Start ClipManager when I sign in"), this);
    form->addRow(QString(), m_startOnBoot);

    root->addLayout(form);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Save"));
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        Hotkey hk;
        if (!HotkeyParser::parse(m_hotkey->text().trimmed(), &hk)) {
            QMessageBox::warning(this, QStringLiteral("Invalid shortcut"),
                                 QStringLiteral("Enter a shortcut like Ctrl+Alt+V or F6."));
            return;
        }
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
        QMessageBox::warning(this, QStringLiteral("Unable to update automatic start"),
                             QStringLiteral("ClipManager could not update your sign-in startup setting."));
        return false;
    }

    m_db->setSetting(QStringLiteral("max_items"), QString::number(m_maxItems->value()));
    m_db->setSetting(QStringLiteral("hotkey"), m_hotkey->text().trimmed());
    m_db->setSetting(QStringLiteral("paste_on_enter"), m_pasteOnEnter->isChecked() ? QStringLiteral("1") : QStringLiteral("0"));
    m_db->setSetting(QStringLiteral("start_hidden"), m_startHidden->isChecked() ? QStringLiteral("1") : QStringLiteral("0"));
    m_db->setSetting(QStringLiteral("start_on_boot"), startOnBoot ? QStringLiteral("1") : QStringLiteral("0"));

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
