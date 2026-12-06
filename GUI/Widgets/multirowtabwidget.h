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

#ifndef MULTIROWTABWIDGET_H
#define MULTIROWTABWIDGET_H

#include <QtWidgets>

// A tab widget whose tabs are split across several rows (one QTabBar per row) above a single page area. Only one tab
// across all rows is selected at a time; every other row shows no selected tab.
class MultiRowTabWidget : public QWidget
{
    Q_OBJECT
public:
    explicit MultiRowTabWidget(int numRows, QWidget *parent = nullptr);

    void addTab(int row, QWidget *page, const QString &label);
    QWidget* currentWidget() const { return stack->currentWidget(); }
    void setCurrentWidget(QWidget *page);

signals:
    void currentChanged(QWidget *page);

protected:
    void paintEvent(QPaintEvent *event) override;

private slots:
    void tabChanged(int index);

private:
    // Each row's tab bar starts with a hidden placeholder tab (index 0). A row that does not hold the selected page is
    // set to its placeholder, so none of its visible tabs is drawn as selected.
    QList<QTabBar*> tabBars;
    QList<QList<QWidget*> > pages;  // pages[row][i] is the page for tab i + 1 of that row.
    QStackedWidget *stack;
    QWidget *pane;

    void selectTab(int row, int index);
};

#endif // MULTIROWTABWIDGET_H
