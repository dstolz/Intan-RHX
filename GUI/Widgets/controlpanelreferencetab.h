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

#ifndef CONTROLPANELREFERENCETAB_H
#define CONTROLPANELREFERENCETAB_H

#include <QtWidgets>

class SystemState;

// Common reference (fork addition): the average or median of the enabled amplifier channels, subtracted from every
// enabled amplifier channel. It can be shown in the main waveform display only (recorded data are not changed; may
// be switched at any time) and/or applied in the data pipeline so that it is in the saved data (only while stopped).
class ControlPanelReferenceTab : public QWidget
{
    Q_OBJECT
public:
    explicit ControlPanelReferenceTab(SystemState *state_, QWidget *parent = nullptr);
    void updateFromState();

private slots:
    void scopeActivated(int index);
    void methodActivated(int index);
    void displayClicked(bool checked);
    void saveClicked(bool checked);

private:
    SystemState *state;

    QComboBox *scopeComboBox;
    QComboBox *methodComboBox;
    QCheckBox *displayCheckBox;
    QCheckBox *saveCheckBox;
    QLabel *statusLabel;
    QLabel *channelReferenceLabel;
    QLabel *overloadLabel;

    int numChannelsWithOwnReference() const;
};

#endif // CONTROLPANELREFERENCETAB_H
