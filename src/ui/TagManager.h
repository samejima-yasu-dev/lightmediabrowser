#pragma once

#include <QObject>
#include <QPoint>
#include <QString>

class Database;
class QTreeWidget;
class QWidget;

/** @brief タグツリーの表示とカテゴリ・タグ操作を管理する */
class TagManager : public QObject
{
    Q_OBJECT
public:
    /** @brief DBとタグツリーを関連付ける */
    TagManager(Database *database, QTreeWidget *tree, QWidget *parent = nullptr);

    /** @brief カテゴリとタグをDBから読み直し、ツリーを再構築する */
    void refresh();

    /**
     * @brief クリック位置に応じたカテゴリ・タグ操作メニューを表示する。
     * @param position タグツリー内のクリック位置
     */
    void showContextMenu(const QPoint &position);

    /**
     * @brief 指定動画の既存割り当てを初期選択にしたタグ編集画面を表示する。
     * @param videoId 動画ID
     * @param videoName ダイアログに表示する動画名
     */
    void assignToVideo(qint64 videoId, const QString &videoName);

    /**
     * @brief カテゴリを追加し、成功時にツリー更新を通知する。
     * @param name 追加するカテゴリ名
     * @return 追加できた場合はtrue
     */
    bool addCategory(const QString &name);

    /**
     * @brief 指定カテゴリにタグを追加する。
     * @param categoryName 追加先カテゴリ
     * @param tagName 追加するタグ名
     * @return 追加できた場合はtrue
     */
    bool addTag(const QString &categoryName, const QString &tagName);

    /**
     * @brief カテゴリとその配下のタグを削除する。
     * @param name 削除するカテゴリ名
     * @return 削除できた場合はtrue
     */
    bool deleteCategory(const QString &name);

    /**
     * @brief タグを削除する。
     * @param tagId 削除するタグID
     * @return 削除できた場合はtrue
     */
    bool deleteTag(qint64 tagId);

signals:
    /** @brief タグ選択IDを通知するためのシグナル */
    void tagSelectionChanged(qint64 tagId);
    /** @brief タグ定義または動画割り当ての変更を通知する */
    void libraryChanged();

private:
    Database *m_database;
    QTreeWidget *m_tree;
};
