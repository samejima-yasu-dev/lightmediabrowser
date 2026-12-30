#pragma once

#include <QList>
#include <QRect>

/**
 * @brief ビューポートと交差する一覧セルのインデックスを返す。
 * @param itemRects 一覧内の各セルの矩形
 * @param viewport 表示領域の矩形
 * @return 表示領域と交差するセルのインデックス
 */
inline QList<int> visibleThumbnailRows(const QList<QRect> &itemRects, const QRect &viewport)
{
    QList<int> rows;
    for (int index = 0; index < itemRects.size(); ++index) {
        if (itemRects.at(index).intersects(viewport)) rows.append(index);
    }
    return rows;
}
