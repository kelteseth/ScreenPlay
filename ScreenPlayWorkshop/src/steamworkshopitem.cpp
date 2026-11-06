// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "steamworkshopitem.h"

#include <QStringList>
namespace ScreenPlayWorkshop {

SteamWorkshopItem::SteamWorkshopItem(const QString& name, const QUrl& absolutePath, const quint64 appID)
    : QObject()
    , m_name { name }
    , m_absolutePath { absolutePath }
    , m_uploadProgress { 0 }
    , m_appID { appID }
{
    QObject::connect(&m_updateTimer, &QTimer::timeout, this, &SteamWorkshopItem::checkUploadProgress);
}

void SteamWorkshopItem::createWorkshopItem()
{
    if (const auto error = loadProject()) {
        // Fail on the next event loop turn: bulkUploadToWorkshop is still appending items, and
        // UploadListModel would otherwise see this one as the only item and end the upload.
        QMetaObject::invokeMethod(this, [this, error = *error] { fail(ScreenPlayCore::Steam::EResult::K_EResultFileNotFound, error); }, Qt::QueuedConnection);
        return;
    }

    SteamAPICall_t hSteamAPICall = SteamUGC()->CreateItem(m_appID, EWorkshopFileType::k_EWorkshopFileTypeCommunity);
    SteamAsyncCall<CreateItemResult_t>::create(
        hSteamAPICall,
        [this](CreateItemResult_t* cb, bool io) { uploadItemToWorkshop(cb, io); },
        this);
}

void SteamWorkshopItem::checkUploadProgress()
{
    quint64 _itemProcessed = 0;
    quint64 _bytesTotoal = 0;
    EItemUpdateStatus status = SteamUGC()->GetItemUpdateProgress(m_UGCUpdateHandle, &_itemProcessed, &_bytesTotoal);

    const auto newState = static_cast<ScreenPlayCore::Steam::EItemUpdateStatus>(status);
    const bool stateChanged = (newState != m_uploadState);

    setUploadState(newState);

    // Only log when state changes to reduce console spam
    if (stateChanged) {
        qInfo() << name() << "state:" << status << "progress:" << uploadProgress() << "%";
    }

    // Calculate progress from bytes if available
    if (_bytesTotoal > 0) {
        float progress = static_cast<float>(_itemProcessed) / static_cast<float>(_bytesTotoal);
        // Clamp to valid range and convert to percentage
        if (progress >= 0.0f && progress <= 1.0f) {
            setUploadProgress(static_cast<int>(progress * 100));
        }
    }
}
void SteamWorkshopItem::uploadItemToWorkshop(CreateItemResult_t* pCallback, bool bIOFailure)
{
    if (bIOFailure || !pCallback) {
        fail(ScreenPlayCore::Steam::EResult::K_EResultIOFailure, tr("Lost the connection to Steam. Please try again."));
        return;
    }

    if (pCallback->m_bUserNeedsToAcceptWorkshopLegalAgreement) {
        emit userNeedsToAcceptWorkshopLegalAgreement();
    }

    if (pCallback->m_eResult != k_EResultOK) {
        fail(static_cast<ScreenPlayCore::Steam::EResult>(pCallback->m_eResult), steamErrorText(pCallback->m_eResult));
        return;
    }

    ScreenPlay::Util util;
    const QString absoluteContentPath = util.toLocal(m_absolutePath.toString());
    auto jsonObjectOpt = util.openJsonFileToObject(absoluteContentPath + "/project.json");

    if (!jsonObjectOpt.has_value()) {
        fail(ScreenPlayCore::Steam::EResult::K_EResultFileNotFound, tr("Could not read project.json."));
        return;
    }

    auto jsonObject = jsonObjectOpt.value();
    const QString preview = absoluteContentPath + "/" + jsonObject.value("preview").toString();

    // Only now we have an workshop id, so we have to add this for later use
    if (!jsonObject.contains("workshopid")) {
        jsonObject.insert("workshopid", QJsonValue::fromVariant(pCallback->m_nPublishedFileId));
    }

    QString title;
    if (jsonObject.contains("title")) {
        title = jsonObject.value("title").toString();
        setName(title);
    }

    QString description;
    if (jsonObject.contains("description")) {
        description = jsonObject.value("description").toString();
    }

    QString language;
    if (jsonObject.contains("language")) {
        language = jsonObject.value("language").toString();
    }

    QString youtube;
    if (jsonObject.contains("youtube")) {
        youtube = jsonObject.value("youtube").toString();
    }

    QDir absoluteContentdir { absoluteContentPath };

    QStringList tags;
    if (jsonObject.contains("tags")) {
        QJsonArray tagArray = jsonObject.value("tags").toArray();
        for (const QJsonValue& item : tagArray) {
            tags.append(item.toString());
        }
    }

    // Add the type of the project as tag
    if (jsonObject.contains("type")) {
        tags.append(jsonObject.value("type").toString());
    }

    // StartItemUpdate MUST be called before any Set*/Add* calls
    m_UGCUpdateHandle = SteamUGC()->StartItemUpdate(m_appID, pCallback->m_nPublishedFileId);
    if (m_UGCUpdateHandle == k_UGCUpdateHandleInvalid) {
        fail(ScreenPlayCore::Steam::EResult::K_EResultFail, tr("Steam could not start the upload. Please try again."));
        return;
    }

    SteamTagArray tagArray(tags);
    const bool success = SteamUGC()->SetItemTags(m_UGCUpdateHandle, tagArray.get());
    if (!success) {
        qWarning() << "Failed to set item tags";
    }
    SteamUGC()->SetItemTitle(m_UGCUpdateHandle, QByteArray(title.toUtf8().data()));
    SteamUGC()->SetItemDescription(m_UGCUpdateHandle, QByteArray(description.toUtf8()).data());
    SteamUGC()->SetItemUpdateLanguage(m_UGCUpdateHandle, QByteArray(language.toUtf8()).data());
    SteamUGC()->SetItemContent(m_UGCUpdateHandle, QByteArray(absoluteContentPath.toUtf8()).data());
    SteamUGC()->SetItemPreview(m_UGCUpdateHandle, QByteArray(preview.toUtf8()).data());
    SteamUGC()->SetItemVisibility(m_UGCUpdateHandle, ERemoteStoragePublishedFileVisibility::k_ERemoteStoragePublishedFileVisibilityPublic);

    if (!youtube.isEmpty()) {
        SteamUGC()->AddItemPreviewVideo(m_UGCUpdateHandle, QByteArray(youtube.toUtf8().data()));
    }

    // NOTE: preview.jpg is already set as main preview via SetItemPreview above.
    // Do NOT also add it via AddItemPreviewFile — Steam returns k_EResultInvalidParam (8)
    // when the same file appears as both main and additional preview.

    // Upload ONE animated preview: prefer WebP (<1MB), fall back to GIF (<1MB).
    // Steam requires additional previews to be under 1MB.
    bool uploadedAnimatedPreview = false;
    if (jsonObject.contains("previewWEBP")) {
        const QString previewWEBP = jsonObject.value("previewWEBP").toString();
        QFile previewWEBPFile { absoluteContentdir.path() + "/" + previewWEBP };
        qInfo() << "previewWEBP path:" << previewWEBPFile.fileName() << "size:" << previewWEBPFile.size();
        if (previewWEBPFile.exists() && previewWEBPFile.size() <= (1000 * 1000)) {
            SteamUGC()->AddItemPreviewFile(m_UGCUpdateHandle,
                QByteArray(QString { absoluteContentPath + "/" + previewWEBP }.toUtf8()).data(),
                EItemPreviewType::k_EItemPreviewType_Image);
            uploadedAnimatedPreview = true;
            qInfo() << "Uploaded WebP as animated preview";
        }
    }
    if (!uploadedAnimatedPreview && jsonObject.contains("previewGIF")) {
        const QString previewGIF = jsonObject.value("previewGIF").toString();
        QFile previewGIFFile { absoluteContentdir.path() + "/" + previewGIF };
        qInfo() << "previewGIF path:" << previewGIFFile.fileName() << "size:" << previewGIFFile.size();
        if (previewGIFFile.exists() && previewGIFFile.size() <= (1000 * 1000)) {
            SteamUGC()->AddItemPreviewFile(m_UGCUpdateHandle,
                QByteArray(QString { absoluteContentPath + "/" + previewGIF }.toUtf8()).data(),
                EItemPreviewType::k_EItemPreviewType_Image);
            qInfo() << "Uploaded GIF as animated preview (WebP was too large or missing)";
        }
    }

    m_publishedFileId = QVariant::fromValue<uint64>(pCallback->m_nPublishedFileId);
    saveWorkshopID();

    SteamAPICall_t apicall = SteamUGC()->SubmitItemUpdate(m_UGCUpdateHandle, nullptr);
    if (apicall == k_uAPICallInvalid) {
        fail(ScreenPlayCore::Steam::EResult::K_EResultFail, tr("Steam could not start the upload. Please try again."));
        return;
    }

    SteamAsyncCall<SubmitItemUpdateResult_t>::create(
        apicall,
        [this](SubmitItemUpdateResult_t* cb, bool io) { submitItemUpdateStatus(cb, io); },
        this);
    m_updateTimer.start(m_updateTimerInterval);
}

void SteamWorkshopItem::submitItemUpdateStatus(SubmitItemUpdateResult_t* pCallback, bool bIOFailure)
{
    if (bIOFailure || !pCallback) {
        fail(ScreenPlayCore::Steam::EResult::K_EResultIOFailure, tr("Lost the connection to Steam. Please try again."));
        return;
    }

    if (pCallback->m_bUserNeedsToAcceptWorkshopLegalAgreement)
        emit userNeedsToAcceptWorkshopLegalAgreement();

    if (pCallback->m_eResult != k_EResultOK) {
        fail(static_cast<ScreenPlayCore::Steam::EResult>(pCallback->m_eResult), steamErrorText(pCallback->m_eResult));
        return;
    }

    m_updateTimer.stop();
    setStatus(ScreenPlayCore::Steam::EResult::K_EResultOK);
    emit uploadComplete(true);
    setUploadProgress(100);
}

/*!
    \brief Reads the name and preview from project.json and checks the preview Steam needs.
    \return A message for the user when the project cannot be uploaded.
*/
std::optional<QString> SteamWorkshopItem::loadProject()
{
    ScreenPlay::Util util;
    const QString absoluteContentPath = util.toLocal(m_absolutePath.toString());
    const auto project = util.openJsonFileToObject(absoluteContentPath + "/project.json");
    if (!project)
        return tr("Could not read project.json.");

    if (project->contains("title"))
        setName(project->value("title").toString());

    const QString preview = project->value("preview").toString();
    if (preview.isEmpty())
        return tr("This item has no preview image, and Steam needs one. Add an image to the folder and set it as \"preview\" in project.json.");

    const QFileInfo previewFile(absoluteContentPath + "/" + preview);
    setAbsolutePreviewImagePath(previewFile.filePath());
    if (!previewFile.isFile())
        return tr("The preview image %1 is missing.").arg(preview);
    // Steam's limit for the main preview; it rejects the whole update above it.
    if (previewFile.size() > 1000 * 1000)
        return tr("The preview image %1 is larger than 1 MB, which Steam does not accept.").arg(preview);

    return std::nullopt;
}

void SteamWorkshopItem::fail(ScreenPlayCore::Steam::EResult result, const QString& errorText)
{
    qWarning() << "Upload of" << m_absolutePath << "failed:" << errorText;
    m_updateTimer.stop();
    setUploadProgress(0);
    if (m_errorText != errorText) {
        m_errorText = errorText;
        emit errorTextChanged(m_errorText);
    }
    // Last, because UploadListModel ends the whole upload on the final status change.
    setStatus(result);
    emit uploadComplete(false);
}

QString SteamWorkshopItem::steamErrorText(EResult result) const
{
    const QString code = tr("(Steam error %1)").arg(static_cast<int>(result));
    switch (result) {
    case k_EResultNoConnection:
        return tr("No connection to Steam. %1").arg(code);
    case k_EResultNotLoggedOn:
        return tr("You are not logged in to Steam. %1").arg(code);
    case k_EResultInsufficientPrivilege:
        return tr("Your Steam account is currently not allowed to upload, for example because of a lock or a community ban. %1").arg(code);
    case k_EResultBanned:
        return tr("Your Steam account is not allowed to upload to this Workshop. %1").arg(code);
    case k_EResultAccessDenied:
        return tr("Steam denied access to this Workshop item. %1").arg(code);
    case k_EResultTimeout:
        return tr("Steam took too long to answer. Check your Workshop page to see if the item arrived. %1").arg(code);
    case k_EResultServiceUnavailable:
        return tr("The Steam Workshop is unavailable right now. Please try again later. %1").arg(code);
    case k_EResultServiceReadOnly:
        return tr("Steam does not accept uploads from your account for a few days after a password or email change. %1").arg(code);
    case k_EResultInvalidParam:
        return tr("Steam rejected one of the item's fields, such as the title, the tags or the preview image. %1").arg(code);
    case k_EResultFileNotFound:
        return tr("Steam could not find the content folder or the preview image. %1").arg(code);
    case k_EResultDuplicateName:
        return tr("Steam says this preview image is already in use. %1").arg(code);
    case k_EResultLimitExceeded:
        return tr("Your Steam Cloud storage is full. %1").arg(code);
    case k_EResultRateLimitExceeded:
        return tr("Too many uploads in a short time. Please wait a moment and try again. %1").arg(code);
    case k_EResultDuplicateRequest:
        return tr("Steam already received this upload. Refresh your Workshop page. %1").arg(code);
    case k_EResultLockingFailed:
        return tr("Steam is busy with this item. Please try again. %1").arg(code);
    default:
        return tr("Steam rejected the upload. %1").arg(code);
    }
}

void SteamWorkshopItem::saveWorkshopID()
{
    ScreenPlay::Util util;
    const QString path = QUrl::fromUserInput(m_absolutePath.toString() + "/project.json").toLocalFile();
    qInfo() << m_absolutePath << m_publishedFileId << path;
    auto jsonProject = util.openJsonFileToObject(path);

    if (!jsonProject.has_value()) {
        qWarning() << "Could not parse project file!";
        return;
    }

    auto jsonObject = jsonProject.value();
    jsonObject.insert("workshopid", m_publishedFileId.toString());

    qInfo() << "Writing workshopID: " << m_publishedFileId.toString() << "into: " << path;
    if (!util.writeJsonObjectToFile(path, jsonObject)) {
        qWarning() << "Could not write project file!";
    }
}

}

#include "moc_steamworkshopitem.cpp"
