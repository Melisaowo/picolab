#include "findreplace.h"
#include "editorwidget.h"
#include <QKeyEvent>

namespace picolab {

FindReplaceDialog::FindReplaceDialog(QWidget* parent)
    : QDialog(parent) {
    setWindowTitle("Find / Replace");
    setModal(false);
    setWindowFlags(windowFlags() | Qt::WindowStaysOnTopHint);
    setupUi();
}

FindReplaceDialog::~FindReplaceDialog() = default;

void FindReplaceDialog::setupUi() {
    auto* layout = new QGridLayout(this);

    // Mode selector
    m_modeCombo = new QComboBox(this);
    m_modeCombo->addItem("Find", false);
    m_modeCombo->addItem("Replace", true);
    connect(m_modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &FindReplaceDialog::onModeChanged);
    layout->addWidget(new QLabel("Mode:"), 0, 0);
    layout->addWidget(m_modeCombo, 0, 1, 1, 3);

    // Find
    m_findEdit = new QLineEdit(this);
    m_findEdit->setPlaceholderText("Find what...");
    connect(m_findEdit, &QLineEdit::textChanged, this, &FindReplaceDialog::onFindTextChanged);
    connect(m_findEdit, &QLineEdit::returnPressed, this, &FindReplaceDialog::onFindNextClicked);
    layout->addWidget(new QLabel("Find:"), 1, 0);
    layout->addWidget(m_findEdit, 1, 1, 1, 3);

    // Replace
    m_replaceEdit = new QLineEdit(this);
    m_replaceEdit->setPlaceholderText("Replace with...");
    m_replaceEdit->setVisible(false);
    connect(m_replaceEdit, &QLineEdit::returnPressed, this, &FindReplaceDialog::onReplaceClicked);
    layout->addWidget(new QLabel("Replace:"), 2, 0);
    layout->addWidget(m_replaceEdit, 2, 1, 1, 3);

    // Options
    m_caseSensitiveCheck = new QCheckBox("Case sensitive", this);
    m_wholeWordCheck = new QCheckBox("Whole word", this);
    m_regexCheck = new QCheckBox("Regular expression", this);
    layout->addWidget(m_caseSensitiveCheck, 3, 1);
    layout->addWidget(m_wholeWordCheck, 3, 2);
    layout->addWidget(m_regexCheck, 3, 3);

    // Buttons
    m_findNextBtn = new QPushButton("Find Next", this);
    m_findPrevBtn = new QPushButton("Find Previous", this);
    m_replaceBtn = new QPushButton("Replace", this);
    m_replaceAllBtn = new QPushButton("Replace All", this);
    m_closeBtn = new QPushButton("Close", this);

    m_findNextBtn->setDefault(true);
    connect(m_findNextBtn, &QPushButton::clicked, this, &FindReplaceDialog::onFindNextClicked);
    connect(m_findPrevBtn, &QPushButton::clicked, this, &FindReplaceDialog::onFindPreviousClicked);
    connect(m_replaceBtn, &QPushButton::clicked, this, &FindReplaceDialog::onReplaceClicked);
    connect(m_replaceAllBtn, &QPushButton::clicked, this, &FindReplaceDialog::onReplaceAllClicked);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::close);

    layout->addWidget(m_findNextBtn, 4, 1);
    layout->addWidget(m_findPrevBtn, 4, 2);
    layout->addWidget(m_replaceBtn, 5, 1);
    layout->addWidget(m_replaceAllBtn, 5, 2);
    layout->addWidget(m_closeBtn, 4, 3, 2, 1);

    // Result label
    m_resultLabel = new QLabel(this);
    m_resultLabel->setStyleSheet("color: gray;");
    layout->addWidget(m_resultLabel, 6, 0, 1, 4);

    updateUiForMode();

    setLayout(layout);
    resize(450, 0);
}

void FindReplaceDialog::updateUiForMode() {
    m_replaceMode = m_modeCombo->currentData().toBool();
    m_replaceEdit->setVisible(m_replaceMode);
    m_replaceBtn->setVisible(m_replaceMode);
    m_replaceAllBtn->setVisible(m_replaceMode);
    layout()->invalidate();
    adjustSize();
}

void FindReplaceDialog::onModeChanged() {
    updateUiForMode();
}

void FindReplaceDialog::setEditor(EditorWidget* editor) {
    m_editor = editor;
}

void FindReplaceDialog::showFind() {
    m_modeCombo->setCurrentIndex(0);
    show();
    m_findEdit->setFocus();
    m_findEdit->selectAll();
}

void FindReplaceDialog::showReplace() {
    m_modeCombo->setCurrentIndex(1);
    show();
    m_findEdit->setFocus();
    m_findEdit->selectAll();
}

void FindReplaceDialog::onFindTextChanged(const QString& text) {
    bool hasText = !text.trimmed().isEmpty();
    m_findNextBtn->setEnabled(hasText);
    m_findPrevBtn->setEnabled(hasText);
    m_replaceBtn->setEnabled(hasText);
    m_replaceAllBtn->setEnabled(hasText);
}

void FindReplaceDialog::onFindNextClicked() {
    emit findNext(m_findEdit->text(), m_caseSensitiveCheck->isChecked(),
                  m_wholeWordCheck->isChecked(), m_regexCheck->isChecked());
}

void FindReplaceDialog::onFindPreviousClicked() {
    emit findPrevious(m_findEdit->text(), m_caseSensitiveCheck->isChecked(),
                      m_wholeWordCheck->isChecked(), m_regexCheck->isChecked());
}

void FindReplaceDialog::onReplaceClicked() {
    emit replaceNext(m_findEdit->text(), m_replaceEdit->text(),
                     m_caseSensitiveCheck->isChecked(),
                     m_wholeWordCheck->isChecked(), m_regexCheck->isChecked());
}

void FindReplaceDialog::onReplaceAllClicked() {
    emit replaceAll(m_findEdit->text(), m_replaceEdit->text(),
                    m_caseSensitiveCheck->isChecked(),
                    m_wholeWordCheck->isChecked(), m_regexCheck->isChecked());
}

} // namespace picolab