#pragma once
#include <QLayout>
#include <QList>
// Content-sized controls wrap as units; sliders are never squeezed below readable sizes.
class GenerationFlowLayout final : public QLayout {
  public:
    explicit GenerationFlowLayout(QWidget* parent = nullptr);
    ~GenerationFlowLayout() override;
    void addItem(QLayoutItem*) override;
    int count() const override;
    QLayoutItem* itemAt(int) const override;
    QLayoutItem* takeAt(int) override;
    Qt::Orientations expandingDirections() const override;
    bool hasHeightForWidth() const override {
        return true;
    }
    int heightForWidth(int) const override;
    QSize minimumSize() const override;
    QSize sizeHint() const override;
    void setGeometry(const QRect&) override;

  private:
    int arrange(const QRect&, bool apply) const;
    QList<QLayoutItem*> items_;
};
