/*
   SPDX-FileCopyrightText: 2019-2026 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#pragma once

#include "messagecore_export.h"

#include <QByteArray>
#include <QList>
#include <QString>

#include <optional>
namespace MessageCore
{
/*!
 * \class MessageCore::DKIMHeaderParser
 * \inmodule MessageCore
 * \inheaderfile MessageCore/DKIMHeaderParser
 * \brief The DKIMHeaderParser class
 * \author Laurent Montel <montel@kde.org>
 */
class MESSAGECORE_EXPORT DKIMHeaderParser
{
private:
    struct Header {
        QString headerName;
        QString headerValue;
        QByteArray codec;
        QByteArray rawHeader;
        [[nodiscard]] bool isValid() const
        {
            return !headerName.isEmpty();
        }

        [[nodiscard]] bool operator==(const Header &other) const
        {
            return other.headerName == headerName && other.headerValue == headerValue && other.codec == codec;
        }
    };

public:
    /*!
     */
    DKIMHeaderParser();
    /*!
     */
    ~DKIMHeaderParser();
    /*!
     */
    void parse();
    /*!
     */
    void setHead(const QByteArray &head);

    /*!
     */
    [[nodiscard]] QByteArray head() const;

    /*!
     */
    [[nodiscard]] QString headerType(const QString &str);
    /*!
     * Removes the last remaining header named \a name (in lowercase) and returns it,
     * or std::nullopt if there is none.
     */
    [[nodiscard]] std::optional<DKIMHeaderParser::Header> takeHeader(const QString &name);
    /*!
     */
    [[nodiscard]] bool wasAlreadyParsed() const;
    /*!
     */
    void setWasAlreadyParsed(bool wasAlreadyParsed);

    /*!
     */
    [[nodiscard]] bool operator==(const DKIMHeaderParser &other) const;
    /*!
     */
    [[nodiscard]] QList<DKIMHeaderParser::Header> listHeaders() const;

private:
    [[nodiscard]] MESSAGECORE_NO_EXPORT static int findHeaderLineEnd(const QByteArray &src, int &dataBegin, bool *folded);
    [[nodiscard]] MESSAGECORE_NO_EXPORT MessageCore::DKIMHeaderParser::Header extractHeader(const QByteArray &head, const int headerStart, int &endOfFieldBody);
    [[nodiscard]] MESSAGECORE_NO_EXPORT static QByteArray unfoldHeader(const char *header, size_t headerSize);
    QByteArray mHead;
    QList<DKIMHeaderParser::Header> mListHeaders;
    bool mWasAlreadyParsed = false;
};
}
