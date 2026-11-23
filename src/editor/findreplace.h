#pragma once

#include <QObject>
#include <QDialog>
#include <QLineEdit>
#include <QCheckBox>
#include <QPushButton>
#include <QComboBox>
#include <QLabel>
#include <QGridLayout>

namespace picolab {

class EditorWidget;

class FindReplaceDialog : public QDialog {
    Q_OBJECT

public:
    explicit FindReplaceDialog(QWidget* parent = nullptr);
    ~FindReplaceDialog() override;

    void setEditor(EditorWidget* editor);
    void showFind();
    void showReplace();

signals:
    void findNext(const QString& text, bool caseSensitive, bool wholeWord, bool regex);
    void findPrevious(const QString& text, bool caseSensitive, bool wholeWord, bool regex);
    void replaceNext(const QString& findText, const QString& replaceText, bool caseSensitive, bool wholeWord, bool regex);
    void replaceAll(const QString& findText, const QString& replaceText, bool caseSensitive, bool wholeWord, bool regex);

private slots:
    void onFindNextClicked();
    void onFindPreviousClicked();
    void onReplaceClicked();
    void onReplaceAllClicked();
    void onFindTextChanged(const QString& text);
    void onModeChanged();

private:
    void setupUi();
    void updateUiForMode();

    EditorWidget* m_editor = nullptr;

    // UI elements
    QLineEdit* m_findEdit = nullptr;
    QLineEdit* m_replaceEdit = nullptr;
    QCheckBox* m_caseSensitiveCheck = nullptr;
    QCheckBox* m_wholeWordCheck = nullptr;
    QCheckBox* m_regexCheck = nullptr;
    QPushButton* m_findNextBtn = nullptr;
    QPushButton* m_findPrevBtn = nullptr;
    QPushButton* m_replaceBtn = nullptr;
    QPushButton* m_replaceAllBtn = nullptr;
    QPushButton* m_closeBtn = nullptr;
    QComboBox* m_modeCombo = nullptr;
    QLabel* m_resultLabel = nullptr;

    bool m_replaceMode = false;
};

} // namespace picolab