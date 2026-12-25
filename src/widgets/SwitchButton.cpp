#include <FluentQtWidgets/Widgets/SwitchButton.h>

#include <FluentQtWidgets/Color.h>
#include <FluentQtWidgets/StyleSheet.h>
#include <FluentQtWidgets/Theme.h>

#include <QtCore/QEasingCurve>
#include <QtCore/QEvent>
#include <QtCore/QPointF>
#include <QtCore/QPropertyAnimation>
#include <QtCore/QRectF>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPen>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>

namespace FluentQt {

namespace {

constexpr qreal kNormalKnobSize = 12.0;
constexpr qreal kHoverKnobSize = 14.0;
constexpr qreal kPressedKnobWidth = 17.0;
constexpr qreal kPressedKnobHeight = 14.0;
constexpr qreal kKnobSlotWidth = 20.0;
constexpr qreal kTrackLeft = 1.0;
constexpr qreal kOffSliderX = 5.0;
constexpr qreal kOnSliderX = 25.0;
constexpr qreal kDragThreshold = 2.0;
constexpr int kControlFastDuration = 167;
constexpr int kControlFasterDuration = 83;

QEasingCurve fluentDecelerateCurve()
{
    QEasingCurve curve(QEasingCurve::BezierSpline);
    curve.addCubicBezierSegment(QPointF(0.0, 0.0), QPointF(0.0, 1.0), QPointF(1.0, 1.0));
    return curve;
}

QColor interpolateColor(const QColor &from, const QColor &to, qreal progress)
{
    const qreal t = qBound(0.0, progress, 1.0);
    if (t <= 0.0) {
        return from;
    }
    if (t >= 1.0) {
        return to;
    }
    const QColor c0 = (from.alpha() == 0 && to.alpha() > 0) ? QColor(to.red(), to.green(), to.blue(), 0) : from;
    const QColor c1 = (to.alpha() == 0 && from.alpha() > 0) ? QColor(from.red(), from.green(), from.blue(), 0) : to;
    return QColor::fromRgbF(
        c0.redF() + (c1.redF() - c0.redF()) * t,
        c0.greenF() + (c1.greenF() - c0.greenF()) * t,
        c0.blueF() + (c1.blueF() - c0.blueF()) * t,
        c0.alphaF() + (c1.alphaF() - c0.alphaF()) * t);
}

QPointF mouseLocalPos(const QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return event->position();
#else
    return event->localPos();
#endif
}

QPoint mouseGlobalPos(const QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return event->globalPosition().toPoint();
#else
    return event->globalPos();
#endif
}

} // namespace

// --- SwitchIndicator ---

SwitchIndicator::SwitchIndicator(QWidget *parent) : QToolButton(parent)
{
    setCheckable(true);
    setFixedSize(42, 22);
    setCursor(Qt::PointingHandCursor);

    const QEasingCurve decelerate = fluentDecelerateCurve();

    m_slideAni = new QPropertyAnimation(this, "sliderX", this);
    m_slideAni->setDuration(kControlFastDuration);
    m_slideAni->setEasingCurve(decelerate);

    m_knobWidthAni = new QPropertyAnimation(this, "knobWidth", this);
    m_knobWidthAni->setDuration(kControlFasterDuration);
    m_knobWidthAni->setEasingCurve(decelerate);

    m_knobHeightAni = new QPropertyAnimation(this, "knobHeight", this);
    m_knobHeightAni->setDuration(kControlFasterDuration);
    m_knobHeightAni->setEasingCurve(decelerate);

    m_checkedAni = new QPropertyAnimation(this, "checkedProgress", this);
    m_checkedAni->setDuration(kControlFasterDuration);
    m_checkedAni->setEasingCurve(QEasingCurve::Linear);

    connect(this, &QToolButton::toggled, this, &SwitchIndicator::animateToState);
    connect(this, &QToolButton::toggled, this, &SwitchIndicator::checkedChanged);
}

qreal SwitchIndicator::sliderX() const { return m_sliderX; }

qreal SwitchIndicator::knobWidth() const { return m_knobWidth; }

qreal SwitchIndicator::knobHeight() const { return m_knobHeight; }

qreal SwitchIndicator::checkedProgress() const { return m_checkedProgress; }

QColor SwitchIndicator::lightCheckedColor() const { return m_lightCheckedColor; }

QColor SwitchIndicator::darkCheckedColor() const { return m_darkCheckedColor; }

void SwitchIndicator::startDrag(qreal x, bool updateDown)
{
    if (!isEnabled()) {
        return;
    }
    m_isPressActive = true;
    m_isDragging = false;
    m_dragStartX = x;
    m_dragStartSliderX = m_sliderX;
    if (updateDown) {
        setDown(true);
    }
}

bool SwitchIndicator::moveDrag(qreal x)
{
    if (!isEnabled() || !m_isPressActive) {
        return false;
    }
    const qreal delta = x - m_dragStartX;
    if (!m_isDragging && qAbs(delta) < kDragThreshold) {
        return false;
    }
    if (!m_isDragging) {
        m_isDragging = true;
        m_slideAni->stop();
        m_checkedAni->stop();
        updateKnobSize();
    }
    const qreal nextX = qBound(kOffSliderX, m_dragStartSliderX + delta, kOnSliderX);
    m_sliderX = nextX;
    m_checkedProgress = qBound(0.0, (nextX - kOffSliderX) / (kOnSliderX - kOffSliderX), 1.0);
    update();
    return true;
}

bool SwitchIndicator::endDrag()
{
    if (!m_isPressActive) {
        return false;
    }
    m_isPressActive = false;
    if (!m_isDragging) {
        return false;
    }
    m_isDragging = false;
    setDown(false);

    const qreal midpoint = (kOffSliderX + kOnSliderX) / 2.0;
    const bool shouldBeChecked = m_sliderX >= midpoint;
    if (shouldBeChecked != isChecked()) {
        setChecked(shouldBeChecked);
    } else {
        animateToState();
    }
    return true;
}

void SwitchIndicator::setDown(bool isDown)
{
    m_isPressed = isDown;
    QToolButton::setDown(isDown);
    updateKnobSize();
    update();
}

void SwitchIndicator::setHover(bool isHover)
{
    m_isHover = isHover;
    updateKnobSize();
    update();
}

void SwitchIndicator::setLightCheckedColor(const QColor &color)
{
    m_lightCheckedColor = color;
    update();
}

void SwitchIndicator::setDarkCheckedColor(const QColor &color)
{
    m_darkCheckedColor = color;
    update();
}

void SwitchIndicator::setCheckedColor(const QColor &light, const QColor &dark)
{
    m_lightCheckedColor = light;
    m_darkCheckedColor = dark;
    update();
}

void SwitchIndicator::setSliderX(qreal x)
{
    m_sliderX = qBound(kOffSliderX, x, kOnSliderX);
    update();
}

void SwitchIndicator::setKnobWidth(qreal width)
{
    m_knobWidth = qMax(0.0, width);
    update();
}

void SwitchIndicator::setKnobHeight(qreal height)
{
    m_knobHeight = qMax(0.0, height);
    update();
}

void SwitchIndicator::setCheckedProgress(qreal progress)
{
    m_checkedProgress = qBound(0.0, progress, 1.0);
    update();
}

QSize SwitchIndicator::sizeHint() const { return QSize(42, 22); }

bool SwitchIndicator::event(QEvent *event)
{
    switch (event->type()) {
    case QEvent::EnabledChange:
        if (!isEnabled()) {
            m_isPressed = false;
            m_isHover = false;
            m_isPressActive = false;
            m_isDragging = false;
        }
        updateKnobSize();
        update();
        break;
    case QEvent::MouseButtonPress:
        if (static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton && isEnabled()) {
            m_isPressed = true;
            updateKnobSize();
        }
        break;
    case QEvent::Enter:
        if (isEnabled()) {
            m_isHover = true;
            updateKnobSize();
            update();
        }
        break;
    case QEvent::Leave:
        m_isHover = false;
        updateKnobSize();
        update();
        break;
    default:
        break;
    }
    return QToolButton::event(event);
}

QRectF SwitchIndicator::knobRect() const
{
    const qreal progress = qBound(0.0, (m_sliderX - kOffSliderX) / (kOnSliderX - kOffSliderX), 1.0);
    const qreal leftX = kTrackLeft + (kKnobSlotWidth - m_knobHeight) / 2.0;
    const qreal rightX = width() - kTrackLeft - (kKnobSlotWidth - m_knobHeight) / 2.0 - m_knobWidth;
    const qreal x = leftX + progress * (rightX - leftX);
    const qreal y = (height() - m_knobHeight) / 2.0;
    return QRectF(x, y, m_knobWidth, m_knobHeight);
}

void SwitchIndicator::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QRectF track = rect().adjusted(1, 1, -1, -1);
    const qreal r = track.height() / 2.0;

    painter.setPen(borderColor());
    painter.setBrush(backgroundColor());
    painter.drawRoundedRect(track, r, r);

    painter.setPen(Qt::NoPen);
    painter.setBrush(sliderColor());
    const QRectF kr = knobRect();
    painter.drawRoundedRect(kr, kr.height() / 2.0, kr.height() / 2.0);
}

void SwitchIndicator::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && isEnabled()) {
        startDrag(mouseLocalPos(event).x(), true);
    }
    QToolButton::mousePressEvent(event);
}

void SwitchIndicator::mouseMoveEvent(QMouseEvent *event)
{
    if ((event->buttons() & Qt::LeftButton) && moveDrag(mouseLocalPos(event).x())) {
        event->accept();
        return;
    }
    QToolButton::mouseMoveEvent(event);
}

void SwitchIndicator::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && endDrag()) {
        QToolButton::setDown(false);
        m_isPressed = false;
        updateKnobSize();
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton) {
        m_isPressed = false;
        updateKnobSize();
    }
    QToolButton::mouseReleaseEvent(event);
}

void SwitchIndicator::toggleIndicator() { setChecked(!isChecked()); }

void SwitchIndicator::animateToState()
{
    const qreal targetX = isChecked() ? kOnSliderX : kOffSliderX;
    const qreal targetProgress = isChecked() ? 1.0 : 0.0;

    m_slideAni->stop();
    m_checkedAni->stop();

    if (!isVisible()) {
        m_sliderX = targetX;
        m_checkedProgress = targetProgress;
        update();
        return;
    }

    m_slideAni->setStartValue(m_sliderX);
    m_slideAni->setEndValue(targetX);
    m_slideAni->start();

    m_checkedAni->setStartValue(m_checkedProgress);
    m_checkedAni->setEndValue(targetProgress);
    m_checkedAni->start();
}

void SwitchIndicator::updateKnobSize()
{
    qreal targetW = kNormalKnobSize;
    qreal targetH = kNormalKnobSize;
    if (isEnabled()) {
        if (m_isPressed || m_isDragging) {
            targetW = kPressedKnobWidth;
            targetH = kPressedKnobHeight;
        } else if (m_isHover) {
            targetW = kHoverKnobSize;
            targetH = kHoverKnobSize;
        }
    }

    if (!isVisible()) {
        m_knobWidthAni->stop();
        m_knobHeightAni->stop();
        m_knobWidth = targetW;
        m_knobHeight = targetH;
        update();
        return;
    }

    if (m_knobWidthAni->state() != QAbstractAnimation::Running ||
        !qFuzzyCompare(m_knobWidthAni->endValue().toReal(), targetW)) {
        m_knobWidthAni->stop();
        m_knobWidthAni->setStartValue(m_knobWidth);
        m_knobWidthAni->setEndValue(targetW);
        m_knobWidthAni->start();
    }

    if (m_knobHeightAni->state() != QAbstractAnimation::Running ||
        !qFuzzyCompare(m_knobHeightAni->endValue().toReal(), targetH)) {
        m_knobHeightAni->stop();
        m_knobHeightAni->setStartValue(m_knobHeight);
        m_knobHeightAni->setEndValue(targetH);
        m_knobHeightAni->start();
    }
}

QColor SwitchIndicator::fallbackCheckedColor() const { return themeColor(); }

QColor SwitchIndicator::offBackgroundColor() const
{
    const bool isDark = ThemeManager::instance()->effectiveTheme() == Theme::Dark;
    if (!isEnabled()) {
        return Qt::transparent;
    }
    if (m_isPressed || m_isDragging) {
        return isDark ? QColor(255, 255, 255, 18) : QColor(0, 0, 0, 23);
    }
    if (m_isHover) {
        return isDark ? QColor(255, 255, 255, 10) : QColor(0, 0, 0, 15);
    }
    return Qt::transparent;
}

QColor SwitchIndicator::onBackgroundColor() const
{
    const bool isDark = ThemeManager::instance()->effectiveTheme() == Theme::Dark;
    const QColor color = isDark ? m_darkCheckedColor : m_lightCheckedColor;
    const Theme theme = isDark ? Theme::Dark : Theme::Light;
    if (!isEnabled()) {
        return isDark ? QColor(255, 255, 255, 41) : QColor(0, 0, 0, 56);
    }
    if (m_isPressed || m_isDragging) {
        return validColor(color, derivedThemeColor(themeColor(), ThemeColor::Light2, theme));
    }
    if (m_isHover) {
        return validColor(color, derivedThemeColor(themeColor(), ThemeColor::Light1, theme));
    }
    return fallbackThemeColor(color.isValid() ? color : fallbackCheckedColor());
}

QColor SwitchIndicator::backgroundColor() const
{
    return interpolateColor(offBackgroundColor(), onBackgroundColor(), m_checkedProgress);
}

QColor SwitchIndicator::borderColor() const
{
    const bool isDark = ThemeManager::instance()->effectiveTheme() == Theme::Dark;
    const QColor offColor = isEnabled()
                                ? (isDark ? QColor(255, 255, 255, 153) : QColor(0, 0, 0, 133))
                                : (isDark ? QColor(255, 255, 255, 41) : QColor(0, 0, 0, 56));
    const QColor onColor = isEnabled() ? onBackgroundColor() : Qt::transparent;
    return interpolateColor(offColor, onColor, m_checkedProgress);
}

QColor SwitchIndicator::sliderColor() const
{
    const bool isDark = ThemeManager::instance()->effectiveTheme() == Theme::Dark;
    const QColor offColor = isEnabled()
                                ? (isDark ? QColor(255, 255, 255, 201) : QColor(0, 0, 0, 156))
                                : (isDark ? QColor(255, 255, 255, 96) : QColor(0, 0, 0, 91));
    const QColor onColor = isEnabled()
                               ? (isDark ? QColor(Qt::black) : QColor(Qt::white))
                               : (isDark ? QColor(255, 255, 255, 77) : QColor(255, 255, 255));
    return interpolateColor(offColor, onColor, m_checkedProgress);
}

// --- SwitchButton ---

SwitchButton::SwitchButton(QWidget *parent, IndicatorPosition pos)
    : QWidget(parent), m_onText(tr("On")), m_offText(tr("Off"))
{
    m_indicator = new SwitchIndicator(this);
    m_label = new QLabel(m_offText, this);
    m_layout = new QHBoxLayout(this);
    initWidget();
    setIndicatorPosition(pos);
}

SwitchButton::SwitchButton(const QString &text, QWidget *parent, IndicatorPosition pos) : SwitchButton(parent, pos)
{
    m_offText = text;
    setText(text);
}

void SwitchButton::initWidget()
{
    setAttribute(Qt::WA_StyledBackground);
    installEventFilter(this);
    m_label->installEventFilter(this);
    setFixedHeight(22);

    m_layout->setContentsMargins(2, 0, 0, 0);
    m_layout->setSpacing(12);

    FluentStyleSheet::setRole(this, QStringLiteral("SwitchButton"));
    FluentStyleSheet::apply(m_label, FluentStyleSheetSource::SwitchButton);
    connect(m_indicator, &SwitchIndicator::checkedChanged, this, &SwitchButton::checkedChanged);
    connect(m_indicator, &SwitchIndicator::toggled, this, &SwitchButton::updateText);
}

bool SwitchButton::isChecked() const { return m_indicator->isChecked(); }

QString SwitchButton::text() const { return m_label->text(); }

QString SwitchButton::onText() const { return m_onText; }

QString SwitchButton::offText() const { return m_offText; }

int SwitchButton::spacing() const { return m_layout->spacing(); }

IndicatorPosition SwitchButton::indicatorPosition() const { return m_indicatorPosition; }

IndicatorPosition SwitchButton::indicatorPos() const { return indicatorPosition(); }

QColor SwitchButton::lightTextColor() const { return m_lightTextColor; }

QColor SwitchButton::darkTextColor() const { return m_darkTextColor; }

SwitchIndicator *SwitchButton::indicator() const { return m_indicator; }

QLabel *SwitchButton::label() const { return m_label; }

QHBoxLayout *SwitchButton::hBox() const { return m_layout; }

QHBoxLayout *SwitchButton::hBoxLayout() const { return m_layout; }

void SwitchButton::setIndicatorPos(IndicatorPosition pos) { setIndicatorPosition(pos); }

void SwitchButton::setChecked(bool checked)
{
    m_indicator->setChecked(checked);
}

void SwitchButton::toggle() { m_indicator->setChecked(!m_indicator->isChecked()); }

void SwitchButton::toggleChecked() { toggle(); }

void SwitchButton::setText(const QString &text)
{
    m_label->setText(text);
    adjustSize();
}

void SwitchButton::setOnText(const QString &text)
{
    m_onText = text;
    updateText();
}

void SwitchButton::setOffText(const QString &text)
{
    m_offText = text;
    updateText();
}

void SwitchButton::setSpacing(int spacing)
{
    m_layout->setSpacing(spacing);
    update();
}

void SwitchButton::setLightTextColor(const QColor &color)
{
    setTextColor(color, m_darkTextColor);
}

void SwitchButton::setDarkTextColor(const QColor &color)
{
    setTextColor(m_lightTextColor, color);
}

void SwitchButton::setTextColor(const QColor &light, const QColor &dark)
{
    m_lightTextColor = light;
    m_darkTextColor = dark;
    const QString lightQss = QStringLiteral("QLabel{color:%1;}").arg(m_lightTextColor.name(QColor::HexArgb));
    const QString darkQss = QStringLiteral("QLabel{color:%1;}").arg(m_darkTextColor.name(QColor::HexArgb));
    FluentStyleSheet::setCustomStyleSheet(m_label, lightQss, darkQss);
}

void SwitchButton::setCheckedIndicatorColor(const QColor &light, const QColor &dark)
{
    m_indicator->setCheckedColor(light, dark);
}

void SwitchButton::setIndicatorPosition(IndicatorPosition pos)
{
    m_indicatorPosition = pos;
    // takeAt() hands over the layout item (not the widget); removeItem() would leak it.
    while (m_layout->count() > 0) {
        delete m_layout->takeAt(0);
    }
    if (pos == IndicatorPosition::Left) {
        m_layout->addWidget(m_indicator);
        m_layout->addWidget(m_label);
        m_layout->setAlignment(Qt::AlignLeft);
    } else {
        m_layout->addWidget(m_label, 0, Qt::AlignRight);
        m_layout->addWidget(m_indicator, 0, Qt::AlignRight);
        m_layout->setAlignment(Qt::AlignRight);
    }
    update();
}

bool SwitchButton::eventFilter(QObject *obj, QEvent *e)
{
    if ((obj == this || obj == m_label) && isEnabled()) {
        switch (e->type()) {
        // Clicks on the label act like clicks on the indicator: a left press (or the second
        // press of a double-click) released on the button toggles it; dragging across the
        // indicator midpoint toggles on release; other buttons, and a press dragged away
        // without dragging the knob, do nothing.
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
            if (auto *mouseEvent = static_cast<QMouseEvent *>(e); mouseEvent->button() == Qt::LeftButton) {
                const QPoint globalPos = mouseGlobalPos(mouseEvent);
                const qreal posX = m_indicator->mapFromGlobal(globalPos).x();
                m_indicator->startDrag(posX, true);
                if (obj == m_label) {
                    return true;
                }
            }
            break;
        case QEvent::MouseMove:
            if (auto *mouseEvent = static_cast<QMouseEvent *>(e); mouseEvent->buttons() & Qt::LeftButton) {
                const QPoint globalPos = mouseGlobalPos(mouseEvent);
                const qreal posX = m_indicator->mapFromGlobal(globalPos).x();
                if (m_indicator->moveDrag(posX) && obj == m_label) {
                    return true;
                }
            }
            break;
        case QEvent::MouseButtonRelease:
            if (auto *mouseEvent = static_cast<QMouseEvent *>(e); mouseEvent->button() == Qt::LeftButton) {
                const QPoint globalPos = mouseGlobalPos(mouseEvent);
                if (!m_indicator->endDrag()) {
                    const bool click = m_indicator->isDown() && rect().contains(mapFromGlobal(globalPos));
                    m_indicator->setDown(false);
                    if (click) {
                        m_indicator->toggleIndicator();
                    }
                }
                if (obj == m_label) {
                    return true;
                }
            }
            break;
        case QEvent::Enter:
            if (obj == this) {
                m_indicator->setHover(true);
            }
            break;
        case QEvent::Leave:
            if (obj == this) {
                m_indicator->setHover(false);
            }
            break;
        default:
            break;
        }
    }
    return QWidget::eventFilter(obj, e);
}

void SwitchButton::updateText()
{
    setText(isChecked() ? m_onText : m_offText);
}

} // namespace FluentQt
