#pragma once

#include <QDialog>

class Database;
class QCheckBox;
class QLineEdit;
class QSpinBox;
class QLabel;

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
    void showError(const QString &message);

    Database *m_db;
    QSpinBox *m_maxItems = nullptr;
    QLabel *m_error = nullptr;
    QLineEdit *m_hotkey = nullptr;
    QCheckBox *m_pasteOnEnter = nullptr;
    QCheckBox *m_startHidden = nullptr;
    QCheckBox *m_startOnBoot = nullptr;
};
