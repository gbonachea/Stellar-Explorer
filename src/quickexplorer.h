#pragma once

#include <QWidget>
#include <QVariantList>
#include <QTimer>
#include <QQuickPaintedItem>

class FileTab;
class QQmlEngine;
class QQuickWidget;

class ExplorerFrame : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(qreal radius READ radius WRITE setRadius NOTIFY radiusChanged)
    Q_PROPERTY(QColor accent READ accent WRITE setAccent NOTIFY accentChanged)

public:
    explicit ExplorerFrame(QQuickItem *parent = nullptr);
    qreal radius() const { return m_radius; }
    void setRadius(qreal radius);
    QColor accent() const { return m_accent; }
    void setAccent(const QColor &accent);
    static void installThemeImages(QQmlEngine *engine);
    Q_INVOKABLE QColor tone(const QColor &base, const QColor &accent) const;
    void paint(QPainter *painter) override;

signals:
    void radiusChanged();
    void accentChanged();

private:
    QImage m_background;
    QColor m_accent = QColor("#0078d7");
    qreal m_radius = 21;
};

class QuickExplorer : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QVariantList tabs READ tabs NOTIFY locationChanged)
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(QVariantList places READ places CONSTANT)
    Q_PROPERTY(QVariantList storage READ storage CONSTANT)
    Q_PROPERTY(QString path READ path NOTIFY locationChanged)
    Q_PROPERTY(QString filter READ filter NOTIFY locationChanged)
    Q_PROPERTY(int activeTab READ activeTab NOTIFY locationChanged)
    Q_PROPERTY(int iconSize READ iconSize WRITE setIconSize NOTIFY viewChanged)
    Q_PROPERTY(bool listMode READ listMode NOTIFY viewChanged)
    Q_PROPERTY(bool maximized READ isMaximized NOTIFY windowStateChanged)
    Q_PROPERTY(bool trash READ trash NOTIFY locationChanged)
    Q_PROPERTY(QVariantList selectedRows READ selectedRows NOTIFY selectionChanged)
    Q_PROPERTY(QColor accent READ accent NOTIFY accentChanged)
    Q_PROPERTY(bool systemFileIcons READ systemFileIcons NOTIFY viewChanged)

public:
    explicit QuickExplorer(const QString &startPath);
    ~QuickExplorer() override;
    bool isReady() const;
    QVariantList tabs() const;
    QVariantList entries() const;
    QVariantList places() const;
    QVariantList storage() const;
    QVariantList selectedRows() const;
    QString path() const;
    QString filter() const;
    int activeTab() const { return m_activeTab; }
    int iconSize() const;
    void setIconSize(int size);
    bool listMode() const;
    bool trash() const;
    QColor accent() const;
    bool systemFileIcons() const { return m_systemFileIcons; }

    Q_INVOKABLE void addTab(const QString &path);
    Q_INVOKABLE void activateTab(int index);
    Q_INVOKABLE void closeTab(int index);
    Q_INVOKABLE void navigate(const QString &path);
    Q_INVOKABLE void search(const QString &text);
    Q_INVOKABLE void select(int row, bool toggle, bool range);
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void openSelection();
    Q_INVOKABLE bool dropSelection(int row);
    Q_INVOKABLE bool dropFiles(const QList<QUrl> &urls, int row, bool move);
    Q_INVOKABLE void open(int row);
    Q_INVOKABLE void menu(int row, int x, int y);
    Q_INVOKABLE void command(const QString &name);
    Q_INVOKABLE void moveWindow();
    Q_INVOKABLE void resizeWindow(int edges);

signals:
    void locationChanged();
    void entriesChanged();
    void viewChanged();
    void selectionChanged();
    void windowStateChanged();
    void accentChanged();
    void message(const QString &text);

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    FileTab *current() const;
    void watchModel(FileTab *tab);

    QList<FileTab *> m_tabs;
    int m_activeTab = -1;
    QQuickWidget *m_view;
    bool m_systemFileIcons;
    QTimer m_update;
};
