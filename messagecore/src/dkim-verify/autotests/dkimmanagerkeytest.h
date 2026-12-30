/*
   SPDX-FileCopyrightText: 2018-2026 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#pragma once

#include <QObject>

class DKIMManagerKeyTest : public QObject
{
    Q_OBJECT
public:
    explicit DKIMManagerKeyTest(QObject *parent = nullptr);
    ~DKIMManagerKeyTest() override = default;

private Q_SLOTS:
    void shouldRemoveOnlySelectedKey();
};
