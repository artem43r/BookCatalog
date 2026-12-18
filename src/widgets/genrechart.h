/******************************************************************************
* Виджет, который рисует распределение книг каталога по жанрам.
******************************************************************************/

#pragma once

#include "catalogcolumns.h"

#include <QAbstractItemModel>
#include <QMap>
#include <QPainter>
#include <QWidget>

// Рисует компактную диаграмму числа книг по жанрам, учитывая размер окна.
class GenreChart : public QWidget
{
public:
    static constexpr int MIN_CHART_HEIGHT = 130;
    static constexpr int MAX_VISIBLE_GENRES = 5;
    static constexpr int LEFT_INSET = 8;
    static constexpr int TITLE_BASELINE = 18;
    static constexpr int EMPTY_STATE_BASELINE = 42;
    static constexpr int PLOT_TOP = 24;
    static constexpr int PLOT_VERTICAL_INSET = 28;
    static constexpr int LABEL_WIDTH_DIVISOR = 3;
    static constexpr int COUNT_GUTTER = 45;
    static constexpr int LABEL_GAP = 14;
    static constexpr int BAR_VERTICAL_PADDING = 3;
    static constexpr int MIN_PLOT_WIDTH = 1;
    static constexpr int MIN_BAR_SPAN = 2;
    static constexpr int COUNT_GAP = 5;
    static constexpr int COUNT_TEXT_WIDTH = 35;

    // Перерисовываем диаграмму при изменении числа книг в исходной модели.
    explicit GenreChart(QAbstractItemModel *model, QWidget *parent)
        : QWidget(parent), m_model(model)
    {
        setMinimumHeight(MIN_CHART_HEIGHT);
        const auto redraw = [this] { update(); };
        connect(model, &QAbstractItemModel::dataChanged, this, redraw);
        connect(model, &QAbstractItemModel::rowsInserted, this, redraw);
        connect(model, &QAbstractItemModel::rowsRemoved, this, redraw);
        connect(model, &QAbstractItemModel::modelReset, this, redraw);
    }

protected:
    // Ширина столбика пропорциональна числу книг относительно самого частого жанра.
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(palette().color(QPalette::WindowText));
        painter.drawText(LEFT_INSET, TITLE_BASELINE, tr("Книги по жанрам"));

        QMap<QString, int> counts;
        int maximum = 0;
        for (int row = 0; row < m_model->rowCount(); ++row) {
            const QString genre = m_model->index(row, CatalogColumns::GENRE).data().toString();
            maximum = qMax(maximum, ++counts[genre]);
        }
        if (counts.isEmpty()) {
            painter.drawText(LEFT_INSET, EMPTY_STATE_BASELINE, tr("Нет книг"));
            return;
        }

        const int shown = qMin(MAX_VISIBLE_GENRES, int(counts.size()));
        const int lineHeight = (height() - PLOT_VERTICAL_INSET) / shown;
        const int barStart = width() / LABEL_WIDTH_DIVISOR;
        const int barWidth = qMax(MIN_PLOT_WIDTH, width() - barStart - COUNT_GUTTER);
        const int labelWidth = barStart - LABEL_GAP;
        int row = 0;
        for (auto it = counts.cbegin(); it != counts.cend() && row < shown; ++it, ++row) {
            const int y = PLOT_TOP + row * lineHeight;
            painter.drawText(QRect(LEFT_INSET, y, labelWidth, lineHeight), Qt::AlignVCenter,
                             fontMetrics().elidedText(it.key(), Qt::ElideRight, labelWidth));
            // Даже самый редкий показанный жанр должен иметь видимый столбик.
            const int span = qMax(MIN_BAR_SPAN, barWidth * it.value() / maximum);
            const auto bar = QRect(barStart, y, span, lineHeight)
                                 .adjusted(0, BAR_VERTICAL_PADDING, 0, -BAR_VERTICAL_PADDING);
            painter.fillRect(bar,
                             palette().brush(QPalette::Highlight));
            painter.drawText(QRect(barStart + span + COUNT_GAP, y, COUNT_TEXT_WIDTH, lineHeight),
                             Qt::AlignVCenter, QString::number(it.value()));
        }
    }

private:
    QAbstractItemModel *m_model;
};
