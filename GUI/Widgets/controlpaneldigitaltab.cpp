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
#include "controlpaneldigitaltab.h"

ControlPanelDigitalTab::ControlPanelDigitalTab(SystemState *state_, QWidget *parent) :
    QWidget(parent),
    state(state_),
    gridWidget(nullptr),
    scrollArea(nullptr),
    noChannelsLabel(nullptr),
    allLineButton(nullptr),
    allBlockButton(nullptr)
{
    scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setFrameShape(QFrame::NoFrame);

    noChannelsLabel = new QLabel(tr("No digital channels are present."), this);

    allLineButton = new QPushButton(tr("All Line"), this);
    allBlockButton = new QPushButton(tr("All Block"), this);
    connect(allLineButton, SIGNAL(clicked()), this, SLOT(setAllLine()));
    connect(allBlockButton, SIGNAL(clicked()), this, SLOT(setAllBlock()));
    QHBoxLayout *allLayout = new QHBoxLayout;
    allLayout->addWidget(allLineButton);
    allLayout->addWidget(allBlockButton);
    allLayout->addStretch(1);

    QLabel *noteLabel = new QLabel(tr("Block style fills the trace while the line is active and draws a midline across the trace. Markers and shading are "
                                      "drawn across all plots in the channel's color, whether or not the channel is "
                                      "displayed. Display only: recorded data are not changed."), this);
    noteLabel->setWordWrap(true);

    QVBoxLayout *mainLayout = new QVBoxLayout;
    int margin = style()->pixelMetric(QStyle::PM_LayoutLeftMargin);
    mainLayout->setContentsMargins(qMin(margin, 4), margin, qMin(margin, 4), margin);  // Narrow sides so all columns fit.
    mainLayout->addWidget(scrollArea, 1);
    mainLayout->addWidget(noChannelsLabel);
    mainLayout->addLayout(allLayout);
    mainLayout->addWidget(noteLabel);
    setLayout(mainLayout);

    buildRows(digitalChannelNames());
}

QStringList ControlPanelDigitalTab::digitalChannelNames() const
{
    QStringList names;
    for (int g = 0; g < state->signalSources->numBaseGroups(); ++g) {
        SignalGroup *group = state->signalSources->baseGroupByIndex(g);
        if (!group) continue;
        for (int c = 0; c < group->numChannels(); ++c) {
            Channel *channel = group->channelByIndex(c);
            if (channel && channel->isDigital()) names.append(channel->getNativeName());
        }
    }
    return names;
}

void ControlPanelDigitalTab::buildRows(const QStringList &names)
{
    rows.clear();
    gridWidget = new QWidget;  // scrollArea->setWidget() below deletes the previous one and its row widgets.

    QGridLayout *grid = new QGridLayout;
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(4);
    grid->addWidget(new QLabel(tr("<b>Channel</b>"), gridWidget), 0, 0, 1, 2);
    grid->addWidget(new QLabel(tr("<b>Style</b>"), gridWidget), 0, 2);
    grid->addWidget(new QLabel(tr("<b>Invert</b>"), gridWidget), 0, 3, Qt::AlignHCenter);
    grid->addWidget(new QLabel(tr("<b>Markers</b>"), gridWidget), 0, 4);
    grid->addWidget(new QLabel(tr("<b>Shade</b>"), gridWidget), 0, 5, Qt::AlignHCenter);

    for (int i = 0; i < names.size(); ++i) {
        const QString nativeName = names.at(i);
        Row row;
        row.nativeName = nativeName;
        row.swatchLabel = new QLabel(gridWidget);
        row.nameLabel = new QLabel(gridWidget);
        // Fixed width so a long custom name cannot widen the panel; the name is elided and shown in full as a tooltip.
        row.nameLabel->setFixedWidth(row.nameLabel->fontMetrics().horizontalAdvance("DIGITAL-OUT-00") + 2);

        row.styleComboBox = new QComboBox(gridWidget);
        row.styleComboBox->addItem(tr("Line"), "Line");
        row.styleComboBox->addItem(tr("Block"), "Block");
        row.styleComboBox->setToolTip(tr("Line: plot the 0/1 trace. Block: fill the trace while the line is active."));

        row.invertCheckBox = new QCheckBox(gridWidget);
        row.invertCheckBox->setToolTip(tr("Treat low as the active state (blocks, markers, and shading)"));

        row.edgesComboBox = new QComboBox(gridWidget);
        row.edgesComboBox->addItem(tr("None"), "None");
        row.edgesComboBox->addItem(tr("Onset"), "Onset");
        row.edgesComboBox->addItem(tr("Offset"), "Offset");
        row.edgesComboBox->addItem(tr("Both"), "Both");
        row.edgesComboBox->setToolTip(tr("Draw onset and/or offset markers across all plots"));

        row.shadeCheckBox = new QCheckBox(gridWidget);
        row.shadeCheckBox->setToolTip(tr("Shade all plots while this line is active"));

        // Each control sets its channel's display setting at once. The channel is looked up by name each time, so a
        // channel that no longer exists is skipped.
        QComboBox *styleComboBox = row.styleComboBox;
        connect(styleComboBox, QOverload<int>::of(&QComboBox::activated), this, [this, nativeName, styleComboBox](int index) {
            Channel *channel = state->signalSources->channelByName(nativeName);
            if (channel && channel->isDigital()) channel->setDigitalPlotStyle(styleComboBox->itemData(index).toString());
        });
        connect(row.invertCheckBox, &QCheckBox::clicked, this, [this, nativeName](bool checked) {
            Channel *channel = state->signalSources->channelByName(nativeName);
            if (channel && channel->isDigital()) channel->setDigitalInverted(checked);
        });
        QComboBox *edgesComboBox = row.edgesComboBox;
        connect(edgesComboBox, QOverload<int>::of(&QComboBox::activated), this, [this, nativeName, edgesComboBox](int index) {
            Channel *channel = state->signalSources->channelByName(nativeName);
            if (channel && channel->isDigital()) channel->setDigitalOverlayEdges(edgesComboBox->itemData(index).toString());
        });
        connect(row.shadeCheckBox, &QCheckBox::clicked, this, [this, nativeName](bool checked) {
            Channel *channel = state->signalSources->channelByName(nativeName);
            if (channel && channel->isDigital()) channel->setDigitalOverlayShade(checked);
        });

        int gridRow = i + 1;
        grid->addWidget(row.swatchLabel, gridRow, 0);
        grid->addWidget(row.nameLabel, gridRow, 1, Qt::AlignLeft);
        grid->addWidget(row.styleComboBox, gridRow, 2);
        grid->addWidget(row.invertCheckBox, gridRow, 3, Qt::AlignHCenter);
        grid->addWidget(row.edgesComboBox, gridRow, 4);
        grid->addWidget(row.shadeCheckBox, gridRow, 5, Qt::AlignHCenter);
        rows.append(row);
    }
    grid->setColumnStretch(6, 1);  // Any spare width goes after the last column.
    grid->setRowStretch(names.size() + 1, 1);
    gridWidget->setLayout(grid);
    scrollArea->setWidget(gridWidget);

    scrollArea->setVisible(!rows.isEmpty());
    noChannelsLabel->setVisible(rows.isEmpty());
    allLineButton->setEnabled(!rows.isEmpty());
    allBlockButton->setEnabled(!rows.isEmpty());

    updateFromState();
}

void ControlPanelDigitalTab::updateFromState()
{
    QStringList names = digitalChannelNames();
    QStringList shownNames;
    for (const Row &row : rows) shownNames.append(row.nativeName);
    if (names != shownNames) {
        buildRows(names);  // Calls updateFromState() again with matching rows.
        return;
    }

    for (const Row &row : rows) {
        Channel *channel = state->signalSources->channelByName(row.nativeName);
        if (!channel) continue;

        QString fullName = channel->getNativeName();
        if (channel->getCustomName() != channel->getNativeName()) fullName += " (" + channel->getCustomName() + ")";
        if (row.nameLabel->toolTip() != fullName) {
            row.nameLabel->setToolTip(fullName);
            row.swatchLabel->setToolTip(fullName);
            row.nameLabel->setText(row.nameLabel->fontMetrics().elidedText(fullName, Qt::ElideRight,
                                                                           row.nameLabel->width()));
        }

        QColor color = channel->getColor();
        if (row.swatchLabel->property("swatchColor").value<QColor>() != color) {
            QPixmap swatchPixmap(12, 12);
            swatchPixmap.fill(color);
            row.swatchLabel->setPixmap(swatchPixmap);
            row.swatchLabel->setProperty("swatchColor", color);
        }

        // Controls emit only on user action (activated/clicked), so setting them here does not feed back into state.
        int styleIndex = row.styleComboBox->findData(channel->getDigitalPlotStyle());
        if (row.styleComboBox->currentIndex() != styleIndex) row.styleComboBox->setCurrentIndex(styleIndex);
        if (row.invertCheckBox->isChecked() != channel->isDigitalInverted())
            row.invertCheckBox->setChecked(channel->isDigitalInverted());
        int edgesIndex = row.edgesComboBox->findData(channel->getDigitalOverlayEdges());
        if (row.edgesComboBox->currentIndex() != edgesIndex) row.edgesComboBox->setCurrentIndex(edgesIndex);
        if (row.shadeCheckBox->isChecked() != channel->getDigitalOverlayShade())
            row.shadeCheckBox->setChecked(channel->getDigitalOverlayShade());
    }
}

void ControlPanelDigitalTab::setAllLine()
{
    setAllStyles("Line");
}

void ControlPanelDigitalTab::setAllBlock()
{
    setAllStyles("Block");
}

void ControlPanelDigitalTab::setAllStyles(const QString &style)
{
    state->holdUpdate();
    for (const Row &row : rows) {
        Channel *channel = state->signalSources->channelByName(row.nativeName);
        if (channel && channel->isDigital()) channel->setDigitalPlotStyle(style);
    }
    state->releaseUpdate();
}
