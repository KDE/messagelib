/*
   SPDX-FileCopyrightText: 2015-2026 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "richtextcomposersignatures.h"
#include "richtextcomposerng.h"

#include <KIdentityManagementCore/Signature>

#include <QRegularExpression>
#include <QTextBlock>

#include <algorithm>

using namespace MessageComposer;
using namespace Qt::Literals::StringLiterals;

class RichTextComposerSignatures::RichTextComposerSignaturesPrivate
{
public:
    explicit RichTextComposerSignaturesPrivate(RichTextComposerNg *composer)
        : richTextComposer(composer)
    {
    }

    void cleanWhitespaceHelper(const QRegularExpression &regExp, const QString &newText, const KIdentityManagementCore::Signature &sig);
    [[nodiscard]] QList<std::pair<int, int>> signaturePositions(const KIdentityManagementCore::Signature &sig) const;
    RichTextComposerNg *const richTextComposer;
};

RichTextComposerSignatures::RichTextComposerSignatures(MessageComposer::RichTextComposerNg *composer, QObject *parent)
    : QObject(parent)
    , d(new RichTextComposerSignaturesPrivate(composer))
{
}

RichTextComposerSignatures::~RichTextComposerSignatures() = default;

void RichTextComposerSignatures::RichTextComposerSignaturesPrivate::cleanWhitespaceHelper(const QRegularExpression &regExp,
                                                                                          const QString &newText,
                                                                                          const KIdentityManagementCore::Signature &sig)
{
    const QString text = richTextComposer->document()->toPlainText();
    auto matchIt = regExp.globalMatch(text);
    if (!matchIt.hasNext()) {
        return;
    }
    const QList<std::pair<int, int>> sigPositions = signaturePositions(sig);

    QTextCursor cursor(richTextComposer->document());
    // Difference between the positions in the document and in text, due to the replacements
    qsizetype offset = 0;
    while (matchIt.hasNext()) {
        const QRegularExpressionMatch match = matchIt.next();
        // Select the text
        cursor.setPosition(match.capturedStart() + offset);
        cursor.setPosition(match.capturedEnd() + offset, QTextCursor::KeepAnchor);
        // toPlainText() converts non-breaking spaces, so compare with the real text
        if (cursor.selectedText() == newText) {
            continue;
        }
        // Skip quoted text
        if (richTextComposer->isLineQuoted(cursor.block().text())) {
            continue;
        }
        // Skip text inside signatures
        const qsizetype position = match.capturedEnd();
        const bool insideSignature = std::any_of(sigPositions.cbegin(), sigPositions.cend(), [position](const std::pair<int, int> &sigPosition) {
            return position >= sigPosition.first && position <= sigPosition.second;
        });
        if (insideSignature) {
            continue;
        }

        // Replace the text
        cursor.removeSelectedText();
        cursor.insertText(newText);
        offset += newText.length() - match.capturedLength();
    }
}

void RichTextComposerSignatures::cleanWhitespace(const KIdentityManagementCore::Signature &sig)
{
    QTextCursor cursor(d->richTextComposer->document());
    cursor.beginEditBlock();

    // Squeeze tabs and spaces
    d->cleanWhitespaceHelper(QRegularExpression("[\t ]+"_L1), u" "_s, sig);

    // Remove trailing whitespace
    d->cleanWhitespaceHelper(QRegularExpression("[\t ][\n]"_L1), u"\n"_s, sig);

    // Single space lines
    d->cleanWhitespaceHelper(QRegularExpression("[\n]{3,}"_L1), u"\n\n"_s, sig);

    QTextCursor tc = d->richTextComposer->textCursor();
    if (tc.hasSelection()) {
        tc.clearSelection();
        d->richTextComposer->setTextCursor(tc);
    }

    cursor.endEditBlock();
}

QList<std::pair<int, int>>
RichTextComposerSignatures::RichTextComposerSignaturesPrivate::signaturePositions(const KIdentityManagementCore::Signature &sig) const
{
    QList<std::pair<int, int>> signaturePositions;
    if (!sig.rawText().isEmpty()) {
        const QString sigText = sig.toPlainText();
        const QString text = richTextComposer->document()->toPlainText();

        int currentSearchPosition = 0;
        for (;;) {
            // Find the next occurrence of the signature text
            const int currentMatch = text.indexOf(sigText, currentSearchPosition);
            if (currentMatch == -1) {
                break;
            }
            currentSearchPosition = currentMatch + sigText.length();

            signaturePositions.append(std::pair<int, int>(currentMatch, currentMatch + sigText.length()));
        }
    }
    return signaturePositions;
}

bool RichTextComposerSignatures::replaceSignature(const KIdentityManagementCore::Signature &oldSig, const KIdentityManagementCore::Signature &newSig)
{
    bool found = false;
    if (oldSig == newSig) {
        return false;
    }
    const QString oldSigText = oldSig.toPlainText();
    if (oldSigText.isEmpty()) {
        return false;
    }
    QTextCursor cursor(d->richTextComposer->document());
    cursor.beginEditBlock();
    int currentSearchPosition = 0;
    for (;;) {
        // Find the next occurrence of the signature text
        const QString text = d->richTextComposer->document()->toPlainText();
        const int currentMatch = text.indexOf(oldSigText, currentSearchPosition);
        currentSearchPosition = currentMatch;
        if (currentMatch == -1) {
            break;
        }

        // Select the signature
        cursor.setPosition(currentMatch);

        // If the new signature is completely empty, we also want to remove the
        // signature separator, so include it in the selection
        int additionalMove = 0;
        if (newSig.rawText().isEmpty() && QStringView(text).mid(currentMatch - 4, 4) == "-- \n"_L1) {
            cursor.movePosition(QTextCursor::PreviousCharacter, QTextCursor::MoveAnchor, 4);
            additionalMove = 4;
        } else if (newSig.rawText().isEmpty() && QStringView(text).mid(currentMatch - 1, 1) == u'\n') {
            cursor.movePosition(QTextCursor::PreviousCharacter, QTextCursor::MoveAnchor, 1);
            additionalMove = 1;
        }
        cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor, oldSigText.length() + additionalMove);
        // Skip quoted signatures
        if (d->richTextComposer->isLineQuoted(cursor.block().text())) {
            currentSearchPosition += oldSigText.length();
            continue;
        }
        // Remove the old and insert the new signature
        cursor.removeSelectedText();
        d->richTextComposer->setTextCursor(cursor);
        d->richTextComposer->insertSignature(newSig, KIdentityManagementCore::Signature::AtCursor, KIdentityManagementCore::Signature::AddNothing);
        found = true;

        currentSearchPosition += newSig.toPlainText().length();
    }

    cursor.endEditBlock();
    return found;
}

#include "moc_richtextcomposersignatures.cpp"
