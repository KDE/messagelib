/*
   SPDX-FileCopyrightText: 2018-2027 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/
#include "dkimmanagerkeytest.h"
#include "dkim-verify/dkimmanagerkeymodel.h"
#include <QTest>

using namespace Qt::Literals::StringLiterals;
QTEST_GUILESS_MAIN(DKIMManagerKeyTest)

DKIMManagerKeyTest::DKIMManagerKeyTest(QObject *parent)
    : QObject(parent)
{
}

void DKIMManagerKeyTest::shouldRemoveOnlySelectedKey()
{
    // GIVEN two domains sharing the same key
    const MessageCore::KeyInfo first(u"key"_s, u"sel"_s, u"first.org"_s);
    const MessageCore::KeyInfo second(u"key"_s, u"sel"_s, u"second.org"_s);
    MessageCore::DKIMManagerKeyModel model;
    model.setKeyInfos({first, second});

    // WHEN
    model.removeKeyInfos({second});

    // THEN
    QCOMPARE(model.keyInfos(), QList<MessageCore::KeyInfo>{first});

    // WHEN
    model.setKeyInfos({first, second});
    model.removeKeyInfo(second);

    // THEN
    QCOMPARE(model.keyInfos(), QList<MessageCore::KeyInfo>{first});
}

#include "moc_dkimmanagerkeytest.cpp"
