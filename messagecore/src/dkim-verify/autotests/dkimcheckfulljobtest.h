/*
   SPDX-FileCopyrightText: 2019-2026 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#pragma once

#include <QObject>

class DKIMCheckFullJobTest : public QObject
{
    Q_OBJECT
public:
    explicit DKIMCheckFullJobTest(QObject *parent = nullptr);
    ~DKIMCheckFullJobTest() override = default;
private Q_SLOTS:
    void shouldApplyRulesToUnsignedMail();
    void shouldApplyRulesToUnsignedMail_data();
    void shouldHaveDefaultValues();
};
