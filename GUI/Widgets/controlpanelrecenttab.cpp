//------------------------------------------------------------------------------
//
//  Intan Technologies RHX Data Acquisition Software
//  Version 3.5.2
//
//  Copyright (c) 2020-2026 Intan Technologies
//
//  This file is part of the Intan Technologies RHX Data Acquisition Software.
//
//  This program is free software: you can redistribute it and/or modify
//  it under the terms of the GNU General Public License as published
//  by the Free Software Foundation, either version 3 of the License, or
//  (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
//  This software is provided 'as-is', without any express or implied warranty.
//  In no event will the authors be held liable for any damages arising from
//  the use of this software.
//
//  See <https://www.intantech.com> for documentation and product information.
//
//------------------------------------------------------------------------------

#include "controlwindow.h"
#include "controlpanelrecenttab.h"

ControlPanelRecentTab::ControlPanelRecentTab(ControlWindow *controlWindow_, QWidget *parent) :
    QWidget(parent),
    controlWindow(controlWindow_),
    running(false),
    fileButtonGroup(nullptr),
    noFilesLabel(nullptr),
    selectedPathLabel(nullptr),
    loadButton(nullptr),
    rescanCheckBox(nullptr),
    recordCheckBox(nullptr)
{
    // One checkable button per recent file; only one can be selected at a time.
    fileButtonGroup = new QButtonGroup(this);
    fileButtonGroup->setExclusive(true);
    connect(fileButtonGroup, SIGNAL(idClicked(int)), this, SLOT(selectFile(int)));

    QVBoxLayout *filesLayout = new QVBoxLayout;
    for (int i = 0; i < ControlWindow::MaxRecentSettingsFiles; ++i) {
        QPushButton *button = new QPushButton(this);
        button->setCheckable(true);
        button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);  // Long names are elided, not widening the panel.
        fileButtonGroup->addButton(button, i);
        fileButtons.append(button);
        filesLayout->addWidget(button);
    }

    noFilesLabel = new QLabel(tr("(No recent settings files)"), this);
    noFilesLabel->setEnabled(false);
    filesLayout->addWidget(noFilesLabel);

    selectedPathLabel = new QLabel(this);
    selectedPathLabel->setWordWrap(true);
    filesLayout->addWidget(selectedPathLabel);

    QGroupBox *filesGroupBox = new QGroupBox(tr("Recent Settings Files"), this);
    filesGroupBox->setLayout(filesLayout);

    // The options are the same checkable actions shown in File > Recent Settings, so both places stay in step and
    // the choice is remembered across sessions the same way.
    QAction *rescanAction = controlWindow->rescanBeforeRecentLoadOption();
    rescanCheckBox = new QCheckBox(rescanAction->text(), this);
    rescanCheckBox->setChecked(rescanAction->isChecked());
    rescanCheckBox->setToolTip(tr("Rescan ports before the settings file is loaded, as if Rescan Ports had been clicked."));
    connect(rescanCheckBox, SIGNAL(toggled(bool)), rescanAction, SLOT(setChecked(bool)));
    connect(rescanAction, SIGNAL(toggled(bool)), rescanCheckBox, SLOT(setChecked(bool)));

    QVBoxLayout *optionsLayout = new QVBoxLayout;
    optionsLayout->addWidget(rescanCheckBox);

    QAction *recordAction = controlWindow->recordAfterRecentLoadOption();
    if (recordAction) {
        recordCheckBox = new QCheckBox(recordAction->text(), this);
        recordCheckBox->setChecked(recordAction->isChecked());
        recordCheckBox->setToolTip(tr("Start recording after loading. Requires Rescan Ports Before Loading. Recording "
                                      "does not start if the file loads with warnings or no valid filename is set."));
        connect(recordCheckBox, SIGNAL(toggled(bool)), recordAction, SLOT(setChecked(bool)));
        connect(recordAction, SIGNAL(toggled(bool)), recordCheckBox, SLOT(setChecked(bool)));
        connect(recordAction, SIGNAL(enabledChanged(bool)), this, SLOT(updateRecordOptionEnabled()));
        optionsLayout->addWidget(recordCheckBox);
    }

    loadButton = new QPushButton(tr("Load Selected Settings"), this);
    connect(loadButton, SIGNAL(clicked()), this, SLOT(loadSelectedFile()));

    QHBoxLayout *loadLayout = new QHBoxLayout;
    loadLayout->addWidget(loadButton);
    loadLayout->addStretch(1);

    QVBoxLayout *mainLayout = new QVBoxLayout;
    mainLayout->addWidget(filesGroupBox);
    mainLayout->addLayout(optionsLayout);
    mainLayout->addLayout(loadLayout);
    mainLayout->addStretch(1);
    setLayout(mainLayout);

    connect(controlWindow, SIGNAL(recentSettingsFilesChanged()), this, SLOT(updateFileList()));

    updateFileList();
    updateRecordOptionEnabled();
}

void ControlPanelRecentTab::updateForRun()
{
    // Settings cannot be loaded while the controller is running (as with File > Load Settings).
    running = true;
    for (QPushButton *button : fileButtons) button->setEnabled(false);
    rescanCheckBox->setEnabled(false);
    if (recordCheckBox) recordCheckBox->setEnabled(false);
    updateLoadButton();
}

void ControlPanelRecentTab::updateForStop()
{
    running = false;
    for (QPushButton *button : fileButtons) button->setEnabled(true);
    rescanCheckBox->setEnabled(true);
    updateRecordOptionEnabled();
    updateLoadButton();
}

void ControlPanelRecentTab::showEvent(QShowEvent *event)
{
    updateFileList();  // Button text is elided to the current width, and the list may have changed elsewhere.
    QWidget::showEvent(event);
}

void ControlPanelRecentTab::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (event->oldSize().width() != event->size().width()) updateFileList();  // Re-elide names to the new width.
}

void ControlPanelRecentTab::updateFileList()
{
    files = controlWindow->recentSettingsFiles();
    if (!files.contains(selectedFile)) selectedFile.clear();

    // Show the file name alone, or with its folder when another recent file has the same name.
    QStringList fileNames;
    for (const QString &file : files) fileNames.append(QFileInfo(file).fileName());

    for (int i = 0; i < fileButtons.size(); ++i) {
        QPushButton *button = fileButtons.at(i);
        if (i < files.size()) {
            const QFileInfo fileInfo(files.at(i));
            const QString nativePath = QDir::toNativeSeparators(files.at(i));
            QString name = fileNames.at(i);
            if (fileNames.count(name) > 1) {
                name = QDir::toNativeSeparators(fileInfo.dir().dirName() + "/" + name);
            }
            int textWidth = button->width() - 2 * button->fontMetrics().horizontalAdvance(QLatin1Char('M'));
            if (button->isVisible() && textWidth > 0) {
                name = button->fontMetrics().elidedText(name, Qt::ElideMiddle, textWidth);
            }
            name.replace("&", "&&");  // A single '&' would be taken as a mnemonic.
            button->setText(name);
            button->setToolTip(nativePath);
            button->setChecked(files.at(i) == selectedFile);
            button->show();
        } else {
            button->setChecked(false);
            button->hide();
        }
    }
    noFilesLabel->setVisible(files.isEmpty());

    if (selectedFile.isEmpty()) {
        // An exclusive group cannot uncheck its last checked button, so turn exclusivity off briefly.
        fileButtonGroup->setExclusive(false);
        for (QPushButton *button : fileButtons) button->setChecked(false);
        fileButtonGroup->setExclusive(true);
        selectedPathLabel->clear();
        selectedPathLabel->hide();
    } else {
        // Zero-width spaces after each separator let a long path wrap at folder boundaries.
        QString shownPath = QDir::toNativeSeparators(selectedFile);
        shownPath.replace(QDir::separator(), QString(QDir::separator()) + QChar(0x200B));
        selectedPathLabel->setText(shownPath);
        selectedPathLabel->show();
    }

    updateLoadButton();
}

void ControlPanelRecentTab::selectFile(int index)
{
    if (index < 0 || index >= files.size()) return;
    selectedFile = files.at(index);
    updateFileList();
}

void ControlPanelRecentTab::loadSelectedFile()
{
    if (running || selectedFile.isEmpty()) return;
    // Copy: loading reorders the list and may remove a missing file, which updates selectedFile through updateFileList().
    const QString filename = selectedFile;
    controlWindow->loadRecentSettingsFile(filename);
}

void ControlPanelRecentTab::updateRecordOptionEnabled()
{
    if (!recordCheckBox) return;
    QAction *recordAction = controlWindow->recordAfterRecentLoadOption();
    recordCheckBox->setEnabled(!running && recordAction && recordAction->isEnabled());
}

void ControlPanelRecentTab::updateLoadButton()
{
    loadButton->setEnabled(!running && !selectedFile.isEmpty());
}
