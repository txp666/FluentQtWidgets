#pragma once

#include <QtCore/QPointer>
#include <QtWidgets/QHBoxLayout>

class QPushButton;
class QWidget;

namespace FluentQt::Private {

void initDialogActionButton(QPushButton *button, bool isPrimary);

class DialogActionLayout final : public QHBoxLayout
{
  public:
    DialogActionLayout(QWidget *parent, QPushButton *primaryButton, QPushButton *secondaryButton);

    QSize minimumSize() const override;
    QSize sizeHint() const override;
    void setGeometry(const QRect &rect) override;

  private:
    bool isUniformPairActive() const;
    int naturalButtonWidth(QPushButton *button) const;

    QPointer<QPushButton> m_primary;
    QPointer<QPushButton> m_secondary;
};

} // namespace FluentQt::Private
