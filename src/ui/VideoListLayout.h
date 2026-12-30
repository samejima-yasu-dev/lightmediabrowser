#pragma once

#include <QAbstractItemView>
#include <QListWidget>
#include <QScrollBar>
#include <QSize>

inline constexpr int VideoListVerticalPadding = 18; ///< 上下の余白（ピクセル）
inline constexpr int VideoListScrollStep = 6;        ///< ピクセル単位スクロールの刻み

/**
 * @brief アイコンと2行のテキストが収まる一覧セル寸法を計算する。
 */
inline QSize videoListGridSize(const QSize &iconSize, int textLineHeight)
{
    const int contentHeight = iconSize.height() + 2 * textLineHeight + 32;
    return QSize(230, qMax(190, contentHeight));
}

/** @brief セル高と上下余白から一覧の最小高さを計算する。 */
inline int videoListMinimumHeight(const QSize &gridSize)
{
    return gridSize.height() + 2 * VideoListVerticalPadding;
}

/** @brief 一覧をピクセル単位でスクロールさせ、段差を小さくする。 */
inline void configureVideoListScrolling(QListWidget &videoList)
{
    videoList.setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    videoList.verticalScrollBar()->setSingleStep(VideoListScrollStep);
}
