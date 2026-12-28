#pragma once
#include <QQuickItem>
#include <QImage>
#include <atomic>

// Offline orbital layer only. No tile source, HTTP client or map database.
class MapItem : public QQuickItem {
    Q_OBJECT
public:
    MapItem();
    bool isLoaded() const { return isComponentComplete(); }
    int renderedFrames() const { return frames.load(); }
    void setStyleImage(const QString &, const QImage &);
signals:
    void styleLoaded();
protected:
    void componentComplete() override;
    QSGNode *updatePaintNode(QSGNode *, UpdatePaintNodeData *) override;
private:
    QImage atlas, header;
    std::atomic<int> frames{0};
};
