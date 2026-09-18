#pragma once

#include <QDialog>

class Database;
class QCheckBox;
class QLineEdit;
class QSpinBox;

class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(Database *db, QWidget *parent = nullptr);

signals:
    void settingsApplied();

private:
    void load();
    bool save();

    Database *m_db;
    QSpinBox *m_maxItems = nullptr;
    QLineEdit *m_hotkey = nullptr;
    QCheckBox *m_pasteOnEnter = nullptr;
    QCheckBox *m_startHidden = nullptr;
    QCheckBox *m_startOnBoot = nullptr;
};
