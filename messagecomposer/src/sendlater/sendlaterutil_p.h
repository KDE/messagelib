/*
   SPDX-FileCopyrightText: 2013-2027 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QString>

namespace MessageComposer
{
namespace SendLaterUtil
{
[[nodiscard]] QString agentServiceName();
[[nodiscard]] QString dbusPath();
}
}
