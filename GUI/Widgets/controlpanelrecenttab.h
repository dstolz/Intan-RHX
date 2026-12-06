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

#ifndef CONTROLPANELRECENTTAB_H
#define CONTROLPANELRECENTTAB_H

#include <QtWidgets>

class ControlWindow;

// Control panel tab listing the recent settings files (the same list as File > Recent Settings). The user selects a
// file and clicks Load; the Rescan Ports and Start Recording options are the same ones shown in the File menu.
class ControlPanelRecentTab : public QWidget
{
    Q_OBJECT
public:
    explicit ControlPanelRecentTab(ControlWindow *controlWindow_, QWidget *parent = nullptr);
    void updateForRun();
    void updateForStop();

protected:
    void showEvent(QShowEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void updateFileList();
    void selectFile(int index);
    void loadSelectedFile();
    void updateRecordOptionEnabled();

private:
    ControlWindow *controlWindow;

    QStringList files;
    QString selectedFile;
    bool running;

    QButtonGroup *fileButtonGroup;
    QList<QPushButton*> fileButtons;
    QLabel *noFilesLabel;
    QLabel *selectedPathLabel;
    QPushButton *loadButton;
    QCheckBox *rescanCheckBox;
    QCheckBox *recordCheckBox;

    void updateLoadButton();
};

#endif // CONTROLPANELRECENTTAB_H
