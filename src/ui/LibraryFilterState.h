#pragma once

#include <QString>

/** @brief 動画一覧に適用する検索語、絞り込み条件、並び順 */
struct LibraryFilterState
{
    QString query;
    qint64 tagId = 0;
    bool favoritesOnly = false;
    bool duplicatesOnly = false;
    int minPlayCount = 0;
    QString sortKey;

    /**
     * @brief 対応する並び順キーだけを返し、不正値は名前順に正規化する。
     */
    QString normalizedSortKey() const
    {
        const QString key = sortKey.trimmed();
        if (key == QStringLiteral("newest") || key == QStringLiteral("name") ||
            key == QStringLiteral("size") || key == QStringLiteral("plays")) {
            return key;
        }
        return QStringLiteral("name");
    }
};
