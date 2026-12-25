#include "DialogActionLayout_p.h"

#include "../core/FontUtils_p.h"

#include <FluentQtWidgets/StyleSheet.h>

#include <QtCore/QMargins>
#include <QtCore/QRect>
#include <QtCore/Qt>
#include <QtWidgets/QLayoutItem>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QWidget>

namespace FluentQt::Private {

namespace {
constexpr int kDialogActionButtonHeight = 32;
} // namespace

void initDialogActionButton(QPushButton *button, bool isPrimary)
{
    if (!button) {
        return;
    }

    button->setAttribute(Qt::WA_LayoutUsesWidgetRect, true);
    button->setAttribute(Qt::WA_MacShowFocusRect, false);
    button->setCursor(Qt::PointingHandCursor);
    button->setFont(Private::fluentFont(14));
    button->setFixedHeight(kDialogActionButtonHeight);

    if (isPrimary) {
        button->setProperty("fqwDialogAction", true);
        StyleSheetManager::instance()->updateWidget(button);
    }
}

DialogActionLayout::DialogActionLayout(QWidget *parent, QPushButton *primaryButton, QPushButton *secondaryButton)
    : QHBoxLayout(parent)
    , m_primary(primaryButton)
    , m_secondary(secondaryButton)
{
    setContentsMargins(24, 24, 24, 24);
    setSpacing(12);
}

bool DialogActionLayout::isUniformPairActive() const
{
    if (!m_primary || !m_secondary || m_primary->isHidden() || m_secondary->isHidden()) {
        return false;
    }

    bool foundPrimary = false;
    bool foundSecondary = false;
    for (int i = 0; i < count(); ++i) {
        QLayoutItem *item = itemAt(i);
        if (!item) {
            continue;
        }
        if (QWidget *w = item->widget()) {
            if (w == m_primary) {
                foundPrimary = true;
            } else if (w == m_secondary) {
                foundSecondary = true;
            } else if (!w->isHidden()) {
                return false;
            }
        } else if (item->layout()) {
            return false;
        }
    }

    return foundPrimary && foundSecondary;
}

int DialogActionLayout::naturalButtonWidth(QPushButton *button) const
{
    if (!button) {
        return 0;
    }
    button->ensurePolished();
    return qMax(button->minimumWidth(), qMax(button->minimumSizeHint().width(), button->sizeHint().width()));
}

QSize DialogActionLayout::minimumSize() const
{
    if (!isUniformPairActive()) {
        return QHBoxLayout::minimumSize();
    }

    const int m = qMax(naturalButtonWidth(m_primary), naturalButtonWidth(m_secondary));
    const QMargins mar = contentsMargins();
    const int sp = qMax(0, spacing());
    return QSize(mar.left() + m + sp + m + mar.right(), mar.top() + kDialogActionButtonHeight + mar.bottom());
}

QSize DialogActionLayout::sizeHint() const
{
    if (!isUniformPairActive()) {
        return QHBoxLayout::sizeHint();
    }

    const int m = qMax(naturalButtonWidth(m_primary), naturalButtonWidth(m_secondary));
    const QMargins mar = contentsMargins();
    const int sp = qMax(0, spacing());
    return QSize(mar.left() + m + sp + m + mar.right(), mar.top() + kDialogActionButtonHeight + mar.bottom());
}

void DialogActionLayout::setGeometry(const QRect &rect)
{
    if (!isUniformPairActive()) {
        QHBoxLayout::setGeometry(rect);
        return;
    }

    QLayout::setGeometry(rect);

    const QMargins mar = contentsMargins();
    const QRect inner = rect.adjusted(mar.left(), mar.top(), -mar.right(), -mar.bottom());
    const int baseSp = qMax(0, spacing());
    const int avail = qMax(0, inner.width() - baseSp);
    const int btnW = avail / 2;
    const int gap = baseSp + (avail % 2);
    const int btnH = kDialogActionButtonHeight;
    const int btnY = inner.top() + (inner.height() - btnH) / 2;

    const bool rtl = parentWidget() && parentWidget()->isRightToLeft();
    const QRect leftRect(inner.left(), btnY, btnW, btnH);
    const QRect rightRect(inner.left() + btnW + gap, btnY, btnW, btnH);

    m_primary->setGeometry(rtl ? rightRect : leftRect);
    m_secondary->setGeometry(rtl ? leftRect : rightRect);
}

} // namespace FluentQt::Private
