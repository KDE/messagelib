/*
   SPDX-FileCopyrightText: 2018-2027 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "dkimchecksignaturejob.h"

#include "dkimdownloadkeyjob.h"
#include "dkiminfo.h"
#include "dkimkeyrecord.h"
#include "dkimmanagerkey.h"
#include "dkimutil.h"
#include "messagecore_dkimcheckerdebug.h"

#include <KEmailAddress>
#include <QCryptographicHash>
#include <QDateTime>
#include <QRegularExpression>

#include <optional>

#ifdef LIBRESSL_VERSION_NUMBER
#include <openssl/x509.h>
#else
#include <openssl/decoder.h>
#endif
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/rsa.h>

// see https://tools.ietf.org/html/rfc6376
// #define DEBUG_SIGNATURE_DKIM 1
#ifdef DEBUG_SIGNATURE_DKIM
#include <QFile>
#include <QTextStream>
#endif
using namespace Qt::Literals::StringLiterals;
using namespace MessageCore;
DKIMCheckSignatureJob::DKIMCheckSignatureJob(QObject *parent)
    : QObject(parent)
{
}

DKIMCheckSignatureJob::~DKIMCheckSignatureJob() = default;

MessageCore::DKIMCheckSignatureJob::CheckSignatureResult DKIMCheckSignatureJob::createCheckResult() const
{
    MessageCore::DKIMCheckSignatureJob::CheckSignatureResult result;
    result.error = mError;
    result.warning = mWarning;
    result.status = mStatus;
    result.sdid = mDkimInfo.domain();
    result.auid = mDkimInfo.agentOrUserIdentifier();
    result.fromEmail = mFromEmail;
    result.listSignatureAuthenticationResult = mCheckSignatureAuthenticationResult;
    return result;
}

QString DKIMCheckSignatureJob::bodyCanonizationResult() const
{
    return mBodyCanonizationResult;
}

QString DKIMCheckSignatureJob::headerCanonizationResult() const
{
    return mHeaderCanonizationResult;
}

void DKIMCheckSignatureJob::start()
{
    if (!mMessage) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "Item has not a message";
        mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
        Q_EMIT result(createCheckResult());
        deleteLater();
        return;
    }
    if (auto hrd = mMessage->headerByType("DKIM-Signature")) {
        mDkimValue = hrd->asUnicodeString();
    }
    // Store mFromEmail before looking at mDkimValue value. Otherwise we can return a from empty
    if (auto hrd = mMessage->from(KMime::CreatePolicy::DontCreate)) {
        mFromEmail = KEmailAddress::extractEmailAddress(hrd->asUnicodeString());
    }
    if (mDkimValue.isEmpty()) {
        mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::EmailNotSigned;
        Q_EMIT result(createCheckResult());
        deleteLater();
        return;
    }
    qCDebug(MESSAGECORE_DKIMCHECKER_LOG) << "mFromEmail " << mFromEmail;
    if (!mDkimInfo.parseDKIM(mDkimValue)) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "Impossible to parse header" << mDkimValue;
        mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
        Q_EMIT result(createCheckResult());
        deleteLater();
        return;
    }

    const MessageCore::DKIMCheckSignatureJob::DKIMStatus status = checkSignature(mDkimInfo);
    if (status != MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid) {
        mStatus = status;
        Q_EMIT result(createCheckResult());
        deleteLater();
        return;
    }
    // ComputeBodyHash now.
    switch (mDkimInfo.bodyCanonization()) {
    case MessageCore::DKIMInfo::CanonicalizationType::Unknown:
        mError = MessageCore::DKIMCheckSignatureJob::DKIMError::InvalidBodyCanonicalization;
        mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
        Q_EMIT result(createCheckResult());
        deleteLater();
        return;
    case MessageCore::DKIMInfo::CanonicalizationType::Simple:
        mBodyCanonizationResult = bodyCanonizationSimple();
        break;
    case MessageCore::DKIMInfo::CanonicalizationType::Relaxed:
        mBodyCanonizationResult = bodyCanonizationRelaxed();
        break;
    }
    // qDebug() << " bodyCanonizationResult "<< mBodyCanonizationResult << " algorithm " << mDkimInfo.hashingAlgorithm() << mDkimInfo.bodyHash();

    if (mDkimInfo.bodyLengthCount() != -1) { // Verify it.
        if (mDkimInfo.bodyLengthCount() > mBodyCanonizationResult.length()) {
            // length tag exceeds body size
            qCDebug(MESSAGECORE_DKIMCHECKER_LOG) << " mDkimInfo.bodyLengthCount() " << mDkimInfo.bodyLengthCount() << " mBodyCanonizationResult.length() "
                                                 << mBodyCanonizationResult.length();
            mError = MessageCore::DKIMCheckSignatureJob::DKIMError::SignatureTooLarge;
            mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
            Q_EMIT result(createCheckResult());
            deleteLater();
            return;
        } else if (mDkimInfo.bodyLengthCount() < mBodyCanonizationResult.length()) {
            mWarning = MessageCore::DKIMCheckSignatureJob::DKIMWarning::SignatureTooSmall;
        }
        // truncated body to the length specified in the "l=" tag
        mBodyCanonizationResult = mBodyCanonizationResult.left(mDkimInfo.bodyLengthCount());
    }
    // It seems that kmail add a space before this line => it breaks check
    if (mBodyCanonizationResult.startsWith(" This is a multi-part message in MIME format"_L1)) { // Remove it from start
        mBodyCanonizationResult.replace(u" This is a multi-part message in MIME format"_s, u"This is a multi-part message in MIME format"_s);
    }
    // It seems that kmail add a space before this line => it breaks check
    if (mBodyCanonizationResult.startsWith(" This is a cryptographically signed message in MIME format."_L1)) { // Remove it from start
        mBodyCanonizationResult.replace(u" This is a cryptographically signed message in MIME format."_s,
                                        u"This is a cryptographically signed message in MIME format."_s);
    }
    if (mBodyCanonizationResult.startsWith(" \r\n"_L1)) { // Remove it from start
        static const QRegularExpression reg{u"^ \r\n"_s};
        mBodyCanonizationResult.remove(reg);
    }
#ifdef DEBUG_SIGNATURE_DKIM
    QFile caFile(u"/tmp/bodycanon-kmail.txt"_s);
    if (caFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream outStream(&caFile);
        outStream << mBodyCanonizationResult;
        caFile.close();
    }
#endif

    QByteArray resultHash;
    switch (mDkimInfo.hashingAlgorithm()) {
    case DKIMInfo::HashingAlgorithmType::Sha1:
        resultHash = MessageCore::DKIMUtil::generateHash(mBodyCanonizationResult.toLatin1(), QCryptographicHash::Sha1);
        break;
    case DKIMInfo::HashingAlgorithmType::Sha256:
        resultHash = MessageCore::DKIMUtil::generateHash(mBodyCanonizationResult.toLatin1(), QCryptographicHash::Sha256);
        break;
    case DKIMInfo::HashingAlgorithmType::Any:
    case DKIMInfo::HashingAlgorithmType::Unknown:
        mError = MessageCore::DKIMCheckSignatureJob::DKIMError::InsupportedHashAlgorithm;
        mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
        Q_EMIT result(createCheckResult());
        deleteLater();
        return;
    }

    // compare body hash
    qDebug(MESSAGECORE_DKIMCHECKER_LOG) << "resultHash " << resultHash << "mDkimInfo.bodyHash()" << mDkimInfo.bodyHash();
    if (resultHash != mDkimInfo.bodyHash().toLatin1()) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << " Corrupted body hash";
        mError = MessageCore::DKIMCheckSignatureJob::DKIMError::CorruptedBodyHash;
        mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
        Q_EMIT result(createCheckResult());
        deleteLater();
        return;
    }

    if (mDkimInfo.headerCanonization() == MessageCore::DKIMInfo::CanonicalizationType::Unknown) {
        mError = MessageCore::DKIMCheckSignatureJob::DKIMError::InvalidHeaderCanonicalization;
        mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
        Q_EMIT result(createCheckResult());
        deleteLater();
        return;
    }
    // Parse message header
    if (!mHeaderParser.wasAlreadyParsed()) {
        mHeaderParser.setHead(mMessage->head());
        mHeaderParser.parse();
    }

    computeHeaderCanonization(true);
    if (mPolicy.saveKey() == DKIMCheckPolicy::Save) {
        const QString keyValue = MessageCore::DKIMManagerKey::self()->keyValue(mDkimInfo.selector(), mDkimInfo.domain());
        // qDebug() << " mDkimInfo.selector() " << mDkimInfo.selector() << "mDkimInfo.domain()  " << mDkimInfo.domain() << keyValue;
        if (keyValue.isEmpty()) {
            downloadKey(mDkimInfo);
        } else {
            parseDKIMKeyRecord(keyValue, mDkimInfo.domain(), mDkimInfo.selector(), false);
            MessageCore::DKIMManagerKey::self()->updateLastUsed(mDkimInfo.selector(), mDkimInfo.domain());
        }
    } else {
        downloadKey(mDkimInfo);
    }
}

void DKIMCheckSignatureJob::computeHeaderCanonization(bool removeQuoteOnContentType)
{
    // Compute Hash Header
    switch (mDkimInfo.headerCanonization()) {
    case MessageCore::DKIMInfo::CanonicalizationType::Unknown:
        return;
    case MessageCore::DKIMInfo::CanonicalizationType::Simple:
        mHeaderCanonizationResult = headerCanonizationSimple();
        break;
    case MessageCore::DKIMInfo::CanonicalizationType::Relaxed:
        mHeaderCanonizationResult = headerCanonizationRelaxed(removeQuoteOnContentType);
        break;
    }

    //    In hash step 2, the Signer/Verifier MUST pass the following to the
    //       hash algorithm in the indicated order.

    //       1.  The header fields specified by the "h=" tag, in the order
    //           specified in that tag, and canonicalized using the header
    //           canonicalization algorithm specified in the "c=" tag.  Each
    //           header field MUST be terminated with a single CRLF.

    //       2.  The DKIM-Signature header field that exists (verifying) or will
    //           be inserted (signing) in the message, with the value of the "b="
    //           tag (including all surrounding whitespace) deleted (i.e., treated
    //           as the empty string), canonicalized using the header
    //           canonicalization algorithm specified in the "c=" tag, and without
    //           a trailing CRLF.
    // add DKIM-Signature header to the hash input
    // with the value of the "b=" tag (including all surrounding whitespace) deleted

    switch (mDkimInfo.headerCanonization()) {
    case MessageCore::DKIMInfo::CanonicalizationType::Unknown:
        return;
    case MessageCore::DKIMInfo::CanonicalizationType::Simple:
        mHeaderCanonizationResult += "\r\n"_L1 + dkimSignatureCanonizationSimple();
        break;
    case MessageCore::DKIMInfo::CanonicalizationType::Relaxed:
        // Add dkim-signature as lowercase
        mHeaderCanonizationResult += "\r\n"_L1
            + MessageCore::DKIMUtil::headerCanonizationRelaxed(u"dkim-signature"_s,
                                                               MessageCore::DKIMUtil::removeSignatureValue(mDkimValue),
                                                               removeQuoteOnContentType);
        break;
    }
#ifdef DEBUG_SIGNATURE_DKIM
    QFile headerFile(u"/tmp/headercanon-kmail-%1.txt"_s.arg(removeQuoteOnContentType ? "removequote"_L1 : "withquote"_L1));
    if (headerFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream outHeaderStream(&headerFile);
        outHeaderStream << mHeaderCanonizationResult;
        headerFile.close();
    }
#endif
}

void DKIMCheckSignatureJob::setHeaderParser(const DKIMHeaderParser &headerParser)
{
    mHeaderParser = headerParser;
}

void DKIMCheckSignatureJob::setCheckSignatureAuthenticationResult(const QList<DKIMCheckSignatureJob::DKIMCheckSignatureAuthenticationResult> &lst)
{
    mCheckSignatureAuthenticationResult = lst;
}

QString DKIMCheckSignatureJob::messageBody() const
{
    QByteArray body = mMessage->encodedBody();
    // KMime adds a line break in front of a body starting with an empty line or a multipart boundary
    if (body.startsWith('\n')) {
        body.remove(0, 1);
    }
    return QString::fromLatin1(body);
}

QString DKIMCheckSignatureJob::dkimSignatureCanonizationSimple() const
{
    const auto headers = mHeaderParser.listHeaders();
    for (const auto &header : headers) {
        if (header.headerName == "dkim-signature"_L1) {
            const QString rawHeader = QString::fromLatin1(header.rawHeader);
            const qsizetype valueStart = rawHeader.indexOf(u':') + 1;
            return MessageCore::DKIMUtil::headerCanonizationSimple(rawHeader.left(valueStart)
                                                                   + MessageCore::DKIMUtil::removeSignatureValue(rawHeader.mid(valueStart)));
        }
    }
    return {};
}

QString DKIMCheckSignatureJob::bodyCanonizationSimple() const
{
    /*
     * canonicalize the body using the simple algorithm
     * specified in Section 3.4.3 of RFC 6376
     */
    //    The "simple" body canonicalization algorithm ignores all empty lines
    //       at the end of the message body.  An empty line is a line of zero
    //       length after removal of the line terminator.  If there is no body or
    //       no trailing CRLF on the message body, a CRLF is added.  It makes no
    //       other changes to the message body.  In more formal terms, the
    //       "simple" body canonicalization algorithm converts "*CRLF" at the end
    //       of the body to a single "CRLF".

    //       Note that a completely empty or missing body is canonicalized as a
    //       single "CRLF"; that is, the canonicalized length will be 2 octets.

    return MessageCore::DKIMUtil::bodyCanonizationSimple(messageBody());
}

QString DKIMCheckSignatureJob::bodyCanonizationRelaxed() const
{
    /*
     * canonicalize the body using the relaxed algorithm
     * specified in Section 3.4.4 of RFC 6376
     */
    /*
        a.  Reduce whitespace:

            *  Ignore all whitespace at the end of lines.  Implementations
                MUST NOT remove the CRLF at the end of the line.

            *  Reduce all sequences of WSP within a line to a single SP
                character.

        b.  Ignore all empty lines at the end of the message body.  "Empty
            line" is defined in Section 3.4.3.  If the body is non-empty but
            does not end with a CRLF, a CRLF is added.  (For email, this is
            only possible when using extensions to SMTP or non-SMTP transport
            mechanisms.)
        */
    const QString returnValue = MessageCore::DKIMUtil::bodyCanonizationRelaxed(messageBody());
    return returnValue;
}

QString DKIMCheckSignatureJob::headerCanonizationSimple() const
{
    QString headers;

    DKIMHeaderParser parser = mHeaderParser;

    const auto listSignedHeader{mDkimInfo.listSignedHeader()};
    for (const QString &header : listSignedHeader) {
        // A header listed in "h=" but absent from the mail is ignored, an empty one is not
        if (const auto signedHeader = parser.takeHeader(header.toLower())) {
            if (!headers.isEmpty()) {
                headers += "\r\n"_L1;
            }
            headers += MessageCore::DKIMUtil::headerCanonizationSimple(QString::fromLatin1(signedHeader->rawHeader));
        }
    }
    return headers;
}

QString DKIMCheckSignatureJob::headerCanonizationRelaxed(bool removeQuoteOnContentType) const
{
    //    The "relaxed" header canonicalization algorithm MUST apply the
    //       following steps in order:

    //       o  Convert all header field names (not the header field values) to
    //          lowercase.  For example, convert "SUBJect: AbC" to "subject: AbC".

    //       o  Unfold all header field continuation lines as described in
    //          [RFC5322]; in particular, lines with terminators embedded in
    //          continued header field values (that is, CRLF sequences followed by
    //          WSP) MUST be interpreted without the CRLF.  Implementations MUST
    //          NOT remove the CRLF at the end of the header field value.

    //       o  Convert all sequences of one or more WSP characters to a single SP
    //          character.  WSP characters here include those before and after a
    //          line folding boundary.

    //       o  Delete all WSP characters at the end of each unfolded header field
    //          value.

    //       o  Delete any WSP characters remaining before and after the colon
    //          separating the header field name from the header field value.  The
    //          colon separator MUST be retained.

    QString headers;
    DKIMHeaderParser parser = mHeaderParser;
    const auto listSignedHeader = mDkimInfo.listSignedHeader();
    for (const QString &header : listSignedHeader) {
        // A header listed in "h=" but absent from the mail is ignored, an empty one is not
        if (const auto signedHeader = parser.takeHeader(header.toLower())) {
            if (!headers.isEmpty()) {
                headers += "\r\n"_L1;
            }
            headers += MessageCore::DKIMUtil::headerCanonizationRelaxed(header, signedHeader->headerValue, removeQuoteOnContentType);
        }
    }
    return headers;
}

void DKIMCheckSignatureJob::downloadKey(const DKIMInfo &info)
{
    auto job = new DKIMDownloadKeyJob(this);
    job->setDomainName(info.domain());
    job->setSelectorName(info.selector());
    connect(job, &DKIMDownloadKeyJob::error, this, [this](const QString &errorString) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "Impossible to start downloadkey: error returned: " << errorString;
        mError = MessageCore::DKIMCheckSignatureJob::DKIMError::ImpossibleToDownloadKey;
        mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
        Q_EMIT result(createCheckResult());
        deleteLater();
    });
    connect(job, &DKIMDownloadKeyJob::success, this, &DKIMCheckSignatureJob::slotDownloadKeyDone);

    if (!job->start()) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "Impossible to start downloadkey";
        mError = MessageCore::DKIMCheckSignatureJob::DKIMError::ImpossibleToDownloadKey;
        mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
        Q_EMIT result(createCheckResult());
        deleteLater();
    }
}

void DKIMCheckSignatureJob::slotDownloadKeyDone(const QList<QByteArray> &lst, const QString &domain, const QString &selector)
{
    QByteArray ba;
    if (lst.count() != 1) {
        for (const QByteArray &b : lst) {
            ba += b;
        }
        // qCDebug(MESSAGECORE_DKIMCHECKER_LOG) << "Key result has more that 1 element" << lst;
    } else {
        ba = lst.at(0);
    }
    parseDKIMKeyRecord(QString::fromLocal8Bit(ba), domain, selector, true);
}

void DKIMCheckSignatureJob::parseDKIMKeyRecord(const QString &str, const QString &domain, const QString &selector, bool storeKeyValue)
{
    qCDebug(MESSAGECORE_DKIMCHECKER_LOG)
        << "void DKIMCheckSignatureJob::parseDKIMKeyRecord(const QString &str, const QString &domain, const QString &selector, bool storeKeyValue) key:" << str;
    if (!mDkimKeyRecord.parseKey(str)) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "Impossible to parse key record " << str;
        mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
        Q_EMIT result(createCheckResult());
        deleteLater();
        return;
    }
    const QString keyType{mDkimKeyRecord.keyType()};
    if ((keyType != "rsa"_L1) && (keyType != "ed25519"_L1)) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "mDkimKeyRecord key type is unknown " << keyType << " str " << str;
        mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
        Q_EMIT result(createCheckResult());
        deleteLater();
        return;
    }

    // if s flag is set in DKIM key record
    // AUID must be from the same domain as SDID (and not a subdomain)
    if (mDkimKeyRecord.flags().contains("s"_L1)) {
        //                  s  Any DKIM-Signature header fields using the "i=" tag MUST have
        //                     the same domain value on the right-hand side of the "@" in the
        //                     "i=" tag and the value of the "d=" tag.  That is, the "i="
        //                     domain MUST NOT be a subdomain of "d=".  Use of this flag is
        //                     RECOMMENDED unless subdomaining is required.
        if (mDkimInfo.iDomain() != mDkimInfo.domain()) {
            mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
            mError = MessageCore::DKIMCheckSignatureJob::DKIMError::DomainI;
            Q_EMIT result(createCheckResult());
            deleteLater();
            return;
        }
    }
    // TODO add support for ed25119

    // check that the testing flag is not set
    if (mDkimKeyRecord.flags().contains("y"_L1)) {
        if (!mPolicy.verifySignatureWhenOnlyTest()) {
            qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "Testing mode!";
            mError = MessageCore::DKIMCheckSignatureJob::DKIMError::TestKeyMode;
            mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
            Q_EMIT result(createCheckResult());
            deleteLater();
            return;
        }
    }
    if (mDkimKeyRecord.publicKey().isEmpty()) {
        // empty value means that this public key has been revoked
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "mDkimKeyRecord public key is empty. It was revoked ";
        mError = MessageCore::DKIMCheckSignatureJob::DKIMError::PublicKeyWasRevoked;
        mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
        Q_EMIT result(createCheckResult());
        deleteLater();
        return;
    }

    if (storeKeyValue) {
        Q_EMIT storeKey(str, domain, selector);
    }

    verifySignature();
}

void DKIMCheckSignatureJob::verifySignature()
{
    const QString keyType{mDkimKeyRecord.keyType()};
    if (keyType == "rsa"_L1) {
        verifyRSASignature();
    } else if (keyType == "ed25519"_L1) {
        verifyEd25519Signature();
    } else {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << " It's a bug " << keyType;
    }
}

void DKIMCheckSignatureJob::verifyEd25519Signature()
{
    // TODO implement it.
    qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "it's a Ed25519 signed email";
    mError = MessageCore::DKIMCheckSignatureJob::DKIMError::PublicKeyConversionError;
    mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
    Q_EMIT result(createCheckResult());
    deleteLater();
}

using EVPPKeyPtr = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;

static EVPPKeyPtr loadRSAPublicKey(const QByteArray &der)
{
    EVP_PKEY *pubKey = nullptr;
#ifndef LIBRESSL_VERSION_NUMBER
    std::unique_ptr<OSSL_DECODER_CTX, decltype(&OSSL_DECODER_CTX_free)> decoderCtx(
        OSSL_DECODER_CTX_new_for_pkey(&pubKey, "DER", nullptr, "RSA", EVP_PKEY_PUBLIC_KEY, nullptr, nullptr),
        OSSL_DECODER_CTX_free);
    if (!decoderCtx) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "Failed to create OSSL_DECODER_CTX";
        return {nullptr, EVP_PKEY_free};
    }
#endif

    const auto rawDer = QByteArray::fromBase64(der);
#ifdef LIBRESSL_VERSION_NUMBER
    const unsigned char *p = reinterpret_cast<const unsigned char *>(rawDer.constData());
    if ((pubKey = d2i_PUBKEY(nullptr, &p, rawDer.size())) == nullptr) {
#else
    std::unique_ptr<BIO, decltype(&BIO_free)> pubKeyBio(BIO_new_mem_buf(rawDer.constData(), rawDer.size()), BIO_free);
    if (!OSSL_DECODER_from_bio(decoderCtx.get(), pubKeyBio.get())) {
#endif
        // No need to free pubKey, it's initialized by this function only on success
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "Failed to decode public key:" << ERR_error_string(ERR_get_error(), nullptr);
        return {nullptr, EVP_PKEY_free};
    }

    return {pubKey, EVP_PKEY_free};
}

static const EVP_MD *evpAlgo(DKIMInfo::HashingAlgorithmType algo)
{
    switch (algo) {
    case DKIMInfo::HashingAlgorithmType::Sha1:
        return EVP_sha1();
    case DKIMInfo::HashingAlgorithmType::Sha256:
        return EVP_sha256();
    case DKIMInfo::HashingAlgorithmType::Any:
    case DKIMInfo::HashingAlgorithmType::Unknown:
        break;
    }
    return nullptr;
}

static std::optional<bool> doVerifySignature(EVP_PKEY *key, const EVP_MD *md, const QByteArray &signature, const QByteArray &message)
{
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    if (!EVP_MD_CTX_init(ctx.get())) {
        qCDebug(MESSAGECORE_DKIMCHECKER_LOG) << "Failed to initialize signature verification:" << ERR_error_string(ERR_get_error(), nullptr);
        return std::nullopt;
    }

    EVP_PKEY_CTX *pctx = nullptr; // will be free'd automatically when ctx is free'dssss
    if (!EVP_DigestVerifyInit(ctx.get(), &pctx, md, nullptr, key)) {
        qCDebug(MESSAGECORE_DKIMCHECKER_LOG) << "Failed to initialize signature verification:" << ERR_error_string(ERR_get_error(), nullptr);
        return std::nullopt;
    }

    EVP_PKEY_CTX_set_rsa_padding(pctx, RSA_PKCS1_PADDING);
    const auto result = EVP_DigestVerify(ctx.get(),
                                         reinterpret_cast<const unsigned char *>(signature.constData()),
                                         signature.size(),
                                         reinterpret_cast<const unsigned char *>(message.constData()),
                                         message.size());

    if (result <= 0) {
        qCDebug(MESSAGECORE_DKIMCHECKER_LOG) << "Signature verification failed:" << ERR_error_string(ERR_get_error(), nullptr);
        return false;
    }

    qCDebug(MESSAGECORE_DKIMCHECKER_LOG) << "Signature successfully verified";
    return true;
}

void DKIMCheckSignatureJob::verifyRSASignature()
{
    // We need an SSA public key, the message and a signature to verify.
    // First we decode the public key from the DKIM key record (it's in PEM format)

    const auto publicKey = loadRSAPublicKey(mDkimKeyRecord.publicKey().toLatin1());
    if (!publicKey) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "Failed to load public key";
        return verificationFailed(DKIMError::PublicKeyConversionError);
    }
    qCDebug(MESSAGECORE_DKIMCHECKER_LOG) << "Success loading public key";

    // Check minimum key strength
    if (const int keySize = EVP_PKEY_bits(publicKey.get()); keySize < 1024) {
        const int publicRsaTooSmallPolicyValue = mPolicy.publicRsaTooSmallPolicy();
        if (publicRsaTooSmallPolicyValue == DKIMCheckPolicy::Nothing) {
            // Nothing
        } else if (publicRsaTooSmallPolicyValue == DKIMCheckPolicy::Warning) {
            mWarning = MessageCore::DKIMCheckSignatureJob::DKIMWarning::PublicRsaKeyTooSmall;
        } else if (publicRsaTooSmallPolicyValue == DKIMCheckPolicy::Error) {
            mError = MessageCore::DKIMCheckSignatureJob::DKIMError::PublicKeyTooSmall;
            mStatus = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
            Q_EMIT result(createCheckResult());
            deleteLater();
            return;
        }
    } else if (keySize < 2048) {
        // TODO
    }

    // Get the digest algorithm we want to use
    const auto md = evpAlgo(mDkimInfo.hashingAlgorithm());
    if (!md) {
        return verificationFailed(DKIMError::InvalidBodyHashAlgorithm);
    }

    const auto signature = QByteArray::fromBase64(mDkimInfo.signature().remove(u' ').toLatin1());
    if (const auto result = doVerifySignature(publicKey.get(), md, signature, mHeaderCanonizationResult.toLatin1()); !result.has_value()) {
        // OpenSSL failure
        return verificationFailed(DKIMError::ImpossibleToVerifySignature);
    } else if (!result.value()) {
        // Verification failed, retry with canonicalized headers without quotes
        computeHeaderCanonization(false);
        if (const auto result2 = doVerifySignature(publicKey.get(), md, signature, mHeaderCanonizationResult.toLatin1()); !result2.has_value()) {
            // OpenSSL failure
            return verificationFailed(DKIMError::ImpossibleToVerifySignature);
        } else if (!result2.value()) {
            qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "Signature verification failed";
            return verificationFailed(DKIMError::ImpossibleToVerifySignature);
        }
    }

    mStatus = DKIMStatus::Valid;
    Q_EMIT result(createCheckResult());
    deleteLater();
}

void DKIMCheckSignatureJob::verificationFailed(DKIMError error)
{
    mError = error;
    mStatus = DKIMStatus::Invalid;
    Q_EMIT result(createCheckResult());
    deleteLater();
}

DKIMCheckPolicy DKIMCheckSignatureJob::policy() const
{
    return mPolicy;
}

void DKIMCheckSignatureJob::setPolicy(const DKIMCheckPolicy &policy)
{
    mPolicy = policy;
}

DKIMCheckSignatureJob::DKIMWarning DKIMCheckSignatureJob::warning() const
{
    return mWarning;
}

void DKIMCheckSignatureJob::setWarning(DKIMCheckSignatureJob::DKIMWarning warning)
{
    mWarning = warning;
}

std::shared_ptr<KMime::Message> DKIMCheckSignatureJob::message() const
{
    return mMessage;
}

void DKIMCheckSignatureJob::setMessage(const std::shared_ptr<KMime::Message> &message)
{
    mMessage = message;
}

MessageCore::DKIMCheckSignatureJob::DKIMStatus DKIMCheckSignatureJob::checkSignature(const DKIMInfo &info)
{
    const qint64 currentDate = QDateTime::currentSecsSinceEpoch();
    if (info.expireTime() != -1 && info.expireTime() < currentDate) {
        mWarning = DKIMCheckSignatureJob::DKIMWarning::SignatureExpired;
    }
    if (info.signatureTimeStamp() != -1 && info.signatureTimeStamp() > currentDate) {
        mWarning = DKIMCheckSignatureJob::DKIMWarning::SignatureCreatedInFuture;
    }
    if (info.signature().isEmpty()) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "Signature doesn't exist";
        mError = MessageCore::DKIMCheckSignatureJob::DKIMError::MissingSignature;
        return MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
    }
    if (!info.listSignedHeader().contains("from"_L1, Qt::CaseInsensitive)) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "From is not include in headers list";
        mError = MessageCore::DKIMCheckSignatureJob::DKIMError::MissingFrom;
        return MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
    }
    if (info.domain().isEmpty()) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "Domain is not defined.";
        mError = MessageCore::DKIMCheckSignatureJob::DKIMError::DomainNotExist;
        return MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
    }
    if (info.query() != "dns/txt"_L1) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "Query is incorrect: " << info.query();
        mError = MessageCore::DKIMCheckSignatureJob::DKIMError::InvalidQueryMethod;
        return MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
    }

    if ((info.hashingAlgorithm() == MessageCore::DKIMInfo::HashingAlgorithmType::Any)
        || (info.hashingAlgorithm() == MessageCore::DKIMInfo::HashingAlgorithmType::Unknown)) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "body header algorithm is empty";
        mError = MessageCore::DKIMCheckSignatureJob::DKIMError::InvalidBodyHashAlgorithm;
        return MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
    }
    if (info.signingAlgorithm().isEmpty()) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "signature algorithm is empty";
        mError = MessageCore::DKIMCheckSignatureJob::DKIMError::InvalidSignAlgorithm;
        return MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
    }

    if (info.hashingAlgorithm() == DKIMInfo::HashingAlgorithmType::Sha1) {
        if (mPolicy.rsaSha1Policy() == DKIMCheckPolicy::Nothing) {
            // nothing
        } else if (mPolicy.rsaSha1Policy() == DKIMCheckPolicy::Warning) {
            qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "hash algorithm is not secure sha1 : Error";
            mWarning = MessageCore::DKIMCheckSignatureJob::DKIMWarning::HashAlgorithmUnsafe;
        } else if (mPolicy.rsaSha1Policy() == DKIMCheckPolicy::Error) {
            qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "hash algorithm is not secure sha1: Error";
            mError = MessageCore::DKIMCheckSignatureJob::DKIMError::HashAlgorithmUnsafeSha1;
            return MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
        }
    }

    // qDebug() << "info.agentOrUserIdentifier() " << info.agentOrUserIdentifier() << " info.iDomain() " << info.iDomain();
    if (info.iDomain().compare(info.domain(), Qt::CaseInsensitive) != 0 && !info.iDomain().endsWith(u'.' + info.domain(), Qt::CaseInsensitive)) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "AUID is not in a subdomain of SDID";
        mError = MessageCore::DKIMCheckSignatureJob::DKIMError::IDomainError;
        return MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid;
    }
    // Add more test
    // TODO check if info is valid
    return MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid;
}

DKIMCheckSignatureJob::DKIMError DKIMCheckSignatureJob::error() const
{
    return mError;
}

DKIMCheckSignatureJob::DKIMStatus DKIMCheckSignatureJob::status() const
{
    return mStatus;
}

void DKIMCheckSignatureJob::setStatus(DKIMCheckSignatureJob::DKIMStatus status)
{
    mStatus = status;
}

QString DKIMCheckSignatureJob::dkimValue() const
{
    return mDkimValue;
}

bool DKIMCheckSignatureJob::CheckSignatureResult::isValid() const
{
    return status != DKIMCheckSignatureJob::DKIMStatus::Unknown;
}

bool DKIMCheckSignatureJob::CheckSignatureResult::operator!=(const DKIMCheckSignatureJob::CheckSignatureResult &other) const
{
    return !CheckSignatureResult::operator==(other);
}

QDebug operator<<(QDebug d, const DKIMCheckSignatureJob::CheckSignatureResult &t)
{
    d << " error " << t.error;
    d << " warning " << t.warning;
    d << " status " << t.status;
    d << " signedBy " << t.sdid;
    d << " fromEmail " << t.fromEmail;
    d << " auid " << t.auid;
    d << " authenticationResult " << t.listSignatureAuthenticationResult;
    return d;
}

QDebug operator<<(QDebug d, const DKIMCheckSignatureJob::DKIMCheckSignatureAuthenticationResult &t)
{
    d << " method " << t.method;
    d << " errorStr " << t.errorStr;
    d << " status " << t.status;
    d << " sdid " << t.sdid;
    d << " auid " << t.auid;
    d << " inforesult " << t.infoResult;
    return d;
}

bool DKIMCheckSignatureJob::DKIMCheckSignatureAuthenticationResult::isValid() const
{
    // TODO improve it
    return (method != AuthenticationMethod::Unknown);
}

#include "moc_dkimchecksignaturejob.cpp"
