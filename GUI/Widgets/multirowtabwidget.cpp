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

#include "multirowtabwidget.h"

MultiRowTabWidget::MultiRowTabWidget(int numRows, QWidget *parent) :
    QWidget(parent),
    stack(nullptr),
    pane(nullptr)
{
    QVBoxLayout *mainLayout = new QVBoxLayout;
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    for (int row = 0; row < numRows; ++row) {
        QTabBar *tabBar = new QTabBar(this);
        tabBar->setExpanding(false);
        tabBar->setDrawBase(false);  // The pane frame below the last row is drawn in paintEvent().
        // Like QTabWidget, do not let the width of the tabs widen the panel; scroll arrows appear if they do not fit.
        tabBar->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        tabBar->addTab(QString());  // Placeholder; see header.
        tabBar->setTabVisible(0, false);
        connect(tabBar, SIGNAL(currentChanged(int)), this, SLOT(tabChanged(int)));
        tabBars.append(tabBar);
        pages.append(QList<QWidget*>());
        mainLayout->addWidget(tabBar);
    }

    stack = new QStackedWidget(this);
    pane = new QWidget(this);
    QVBoxLayout *paneLayout = new QVBoxLayout;
    int frameWidth = style()->pixelMetric(QStyle::PM_DefaultFrameWidth, nullptr, this);
    paneLayout->setContentsMargins(frameWidth, frameWidth, frameWidth, frameWidth);
    paneLayout->addWidget(stack);
    pane->setLayout(paneLayout);
    mainLayout->addWidget(pane);

    setLayout(mainLayout);
}

void MultiRowTabWidget::addTab(int row, QWidget *page, const QString &label)
{
    if (row < 0 || row >= tabBars.size() || !page) return;
    pages[row].append(page);
    stack->addWidget(page);
    {
        QSignalBlocker blocker(tabBars[row]);
        tabBars[row]->addTab(label);
    }
    if (stack->count() == 1) {
        selectTab(row, 1);
    } else {
        // Adding a tab may move a placeholder row's current index; keep only the selected page's row selected.
        setCurrentWidget(stack->currentWidget());
    }
}

void MultiRowTabWidget::setCurrentWidget(QWidget *page)
{
    for (int row = 0; row < pages.size(); ++row) {
        int i = pages[row].indexOf(page);
        if (i >= 0) {
            selectTab(row, i + 1);
            return;
        }
    }
}

void MultiRowTabWidget::tabChanged(int index)
{
    QTabBar *tabBar = qobject_cast<QTabBar*>(sender());
    int row = tabBars.indexOf(tabBar);
    if (row < 0 || index <= 0) return;  // Ignore the placeholder.
    selectTab(row, index);
}

void MultiRowTabWidget::selectTab(int row, int index)
{
    if (index < 1 || index > pages[row].size()) return;
    for (int r = 0; r < tabBars.size(); ++r) {
        QSignalBlocker blocker(tabBars[r]);
        tabBars[r]->setCurrentIndex(r == row ? index : 0);
    }
    QWidget *page = pages[row].at(index - 1);
    if (stack->currentWidget() != page) {
        stack->setCurrentWidget(page);
        emit currentChanged(page);
    }
    update();
}

void MultiRowTabWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    // Draw the same pane frame QTabWidget draws around its pages.
    QStylePainter painter(this);
    QStyleOptionTabWidgetFrame option;
    option.initFrom(this);
    option.rect = pane->geometry();
    option.lineWidth = style()->pixelMetric(QStyle::PM_DefaultFrameWidth, nullptr, this);
    option.shape = QTabBar::RoundedNorth;
    if (!tabBars.isEmpty()) {
        QTabBar *lastBar = tabBars.last();
        option.tabBarSize = lastBar->sizeHint();
        option.tabBarRect = lastBar->geometry();
    }
    painter.drawPrimitive(QStyle::PE_FrameTabWidget, option);
}
