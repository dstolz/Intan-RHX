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

#include "systemstate.h"
#include "signalsources.h"
#include "channel.h"
#include "controlpanelreferencetab.h"

ControlPanelReferenceTab::ControlPanelReferenceTab(SystemState *state_, QWidget *parent) :
    QWidget(parent),
    state(state_),
    scopeComboBox(nullptr),
    methodComboBox(nullptr),
    displayCheckBox(nullptr),
    saveCheckBox(nullptr),
    statusLabel(nullptr),
    channelReferenceLabel(nullptr),
    overloadLabel(nullptr)
{
    scopeComboBox = new QComboBox(this);
    state->commonReferenceScope->setupComboBox(scopeComboBox);
    scopeComboBox->setToolTip(tr("Which enabled amplifier channels make up the reference of a channel: those of all ports, "
                                 "or those of the channel's own port."));
    connect(scopeComboBox, SIGNAL(activated(int)), this, SLOT(scopeActivated(int)));

    methodComboBox = new QComboBox(this);
    state->commonReferenceMethod->setupComboBox(methodComboBox);
    connect(methodComboBox, SIGNAL(activated(int)), this, SLOT(methodActivated(int)));

    QFormLayout *formLayout = new QFormLayout;
    formLayout->addRow(tr("Channels"), scopeComboBox);
    formLayout->addRow(tr("Method"), methodComboBox);

    displayCheckBox = new QCheckBox(tr("Show in waveform display"), this);
    displayCheckBox->setToolTip(tr("Subtract the common reference from the amplifier waveforms in the main display only. "
                                   "Recorded data are not changed. May be switched at any time."));
    connect(displayCheckBox, SIGNAL(clicked(bool)), this, SLOT(displayClicked(bool)));

    saveCheckBox = new QCheckBox(tr("Apply to saved data"), this);
    saveCheckBox->setToolTip(tr("Subtract the common reference from the amplifier data before filtering. The saved "
                                "waveforms and everything else are then referenced. May be switched only while stopped."));
    connect(saveCheckBox, SIGNAL(clicked(bool)), this, SLOT(saveClicked(bool)));

    QGroupBox *groupBox = new QGroupBox(tr("Common Reference"), this);
    QVBoxLayout *groupLayout = new QVBoxLayout;
    groupLayout->addLayout(formLayout);
    groupLayout->addWidget(displayCheckBox);
    groupLayout->addWidget(saveCheckBox);
    groupBox->setLayout(groupLayout);

    statusLabel = new QLabel(this);
    statusLabel->setWordWrap(true);
    channelReferenceLabel = new QLabel(this);
    channelReferenceLabel->setWordWrap(true);
    overloadLabel = new QLabel(tr("<span style=\"color:red\">The display reference was turned off because the display "
                                  "could not keep up with it.</span>"), this);
    overloadLabel->setWordWrap(true);
    overloadLabel->hide();

    QLabel *noteLabel = new QLabel(tr("The reference is the average or median, at each sample, of the enabled amplifier "
                                      "channels, and is subtracted from each of them.<br><br>"
                                      "<b>Show in waveform display</b> changes only the amplifier waveforms in the main "
                                      "display. Saved data, spike detection, the analysis tools, audio, and TCP output "
                                      "use the unreferenced signals. The reference is calculated after filtering.<br><br>"
                                      "<b>Apply to saved data</b> subtracts the reference before filtering, for as long "
                                      "as the controller runs. Saved waveforms, spikes, the display, the analysis tools, "
                                      "audio, and TCP output are all referenced, and the unreferenced data are not kept."),
                                   this);
    noteLabel->setWordWrap(true);

    QVBoxLayout *mainLayout = new QVBoxLayout;
    mainLayout->addWidget(groupBox);
    mainLayout->addWidget(statusLabel);
    mainLayout->addWidget(overloadLabel);
    mainLayout->addWidget(channelReferenceLabel);
    mainLayout->addWidget(noteLabel);
    mainLayout->addStretch(1);

    // The notes are long: scroll rather than widen or lengthen the control panel.
    QWidget *contents = new QWidget;
    contents->setLayout(mainLayout);
    QScrollArea *scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setWidget(contents);

    QVBoxLayout *outerLayout = new QVBoxLayout;
    outerLayout->setContentsMargins(0, 0, 0, 0);
    outerLayout->addWidget(scrollArea);
    setLayout(outerLayout);

    updateFromState();
}

void ControlPanelReferenceTab::updateFromState()
{
    const bool save = state->commonReferenceSave->getValue();
    const bool display = state->commonReferenceDisplay->getValue();
    const bool running = state->running;

    scopeComboBox->setCurrentIndex(state->commonReferenceScope->getIndex());
    methodComboBox->setCurrentIndex(state->commonReferenceMethod->getIndex());
    scopeComboBox->setEnabled(!state->commonReferenceScope->isRestricted());
    methodComboBox->setEnabled(!state->commonReferenceMethod->isRestricted());

    // With the reference applied to the saved data, the display shows referenced data whatever its own setting is.
    displayCheckBox->setChecked(display || save);
    displayCheckBox->setEnabled(!save);
    saveCheckBox->setChecked(save);
    saveCheckBox->setEnabled(!state->commonReferenceSave->isRestricted());

    QString status;
    if (save) {
        status = tr("<span style=\"color:red\"><b>The common reference is applied to saved data.</b></span>");
        if (running) status += tr(" Stop the controller to change it.");
    } else if (display) {
        status = tr("<b>The common reference is shown in the display only.</b> Saved data are not referenced.");
    } else {
        status = tr("The common reference is off.");
    }
    statusLabel->setText(status);

    if (display && !save) state->commonReferenceDisplayOverloaded = false;  // Turned on again.
    overloadLabel->setVisible(state->commonReferenceDisplayOverloaded && !display && !save);

    const int numOwn = (save || display) ? numChannelsWithOwnReference() : 0;
    if (numOwn > 0 && save) {
        channelReferenceLabel->setText(tr("%n channel(s) have a reference selected with Set Reference. It is not used "
                                          "while the common reference is applied to saved data.", "", numOwn));
    } else if (numOwn > 0) {
        channelReferenceLabel->setText(tr("%n channel(s) have a reference selected with Set Reference. That reference "
                                          "is applied to saved data, and the display reference is calculated from "
                                          "the channels after it has been subtracted.", "", numOwn));
    }
    channelReferenceLabel->setVisible(numOwn > 0);
}

int ControlPanelReferenceTab::numChannelsWithOwnReference() const
{
    int count = 0;
    for (int port = 0; port < state->signalSources->numPortGroups(); ++port) {
        SignalGroup *group = state->signalSources->portGroupByIndex(port);
        if (!group) continue;
        for (int i = 0; i < group->numChannels(); ++i) {
            Channel *channel = group->channelByIndex(i);
            if (!channel || channel->getSignalType() != AmplifierSignal || !channel->isEnabled()) continue;
            if (channel->getReference().toLower() != "hardware") ++count;
        }
    }
    return count;
}

void ControlPanelReferenceTab::scopeActivated(int index)
{
    if (!state->commonReferenceScope->isRestricted()) state->commonReferenceScope->setIndex(index);
    updateFromState();
}

void ControlPanelReferenceTab::methodActivated(int index)
{
    if (!state->commonReferenceMethod->isRestricted()) state->commonReferenceMethod->setIndex(index);
    updateFromState();
}

void ControlPanelReferenceTab::displayClicked(bool checked)
{
    if (checked) state->commonReferenceDisplayOverloaded = false;
    state->commonReferenceDisplay->setValue(checked);
    updateFromState();
}

void ControlPanelReferenceTab::saveClicked(bool checked)
{
    if (state->commonReferenceSave->isRestricted()) {
        updateFromState();
        return;
    }
    if (checked) {
        const QMessageBox::StandardButton answer =
                QMessageBox::warning(this, tr("Apply Common Reference to Saved Data"),
                                     tr("The common reference will be subtracted from every enabled amplifier channel "
                                        "before filtering. Saved waveforms and spikes, the display, the analysis tools, "
                                        "audio, and TCP output will all be referenced, and the unreferenced data will "
                                        "not be saved.\n\nReferences selected for individual channels with Set "
                                        "Reference are not used while this is on.\n\nThe data file header does not "
                                        "record this setting; it is in the settings file saved with the data.\n\n"
                                        "Apply the common reference to saved data?"),
                                     QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Yes) {
            updateFromState();
            return;
        }
    }
    state->commonReferenceSave->setValue(checked);
    updateFromState();
}
