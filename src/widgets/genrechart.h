#pragma once

#include <QAbstractItemModel>
#include <QMap>
#include <QPainter>
#include <QWidget>

// Paints a compact, responsive count of books grouped by genre.
class GenreChart : public QWidget
{
public:
    static constexpr int MIN_CHART_HEIGHT = 130;
    static constexpr int MAX_VISIBLE_GENRES = 5;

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
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(palette().color(QPalette::WindowText));
        painter.drawText(8, 18, tr("Книги по жанрам"));

        QMap<QString, int> counts;
        int maximum = 1;
        for (int row = 0; row < m_model->rowCount(); ++row) {
            const QString genre = m_model->index(row, 2).data().toString();
            maximum = qMax(maximum, ++counts[genre]);
        }
        if (counts.isEmpty()) {
            painter.drawText(8, 42, tr("Нет книг"));
            return;
        }

        const int shown = qMin(MAX_VISIBLE_GENRES, int(counts.size()));
        const int lineHeight = (height() - 28) / shown;
        const int barStart = width() / 3;
        const int barWidth = qMax(1, width() - barStart - 45);
        int row = 0;
        for (auto it = counts.cbegin(); it != counts.cend() && row < shown; ++it, ++row) {
            const int y = 24 + row * lineHeight;
            painter.drawText(QRect(8, y, barStart - 14, lineHeight), Qt::AlignVCenter,
                             fontMetrics().elidedText(it.key(), Qt::ElideRight, barStart - 14));
            const int span = qMax(2, barWidth * it.value() / maximum);
            painter.fillRect(QRect(barStart, y + 3, span, lineHeight - 6),
                             palette().brush(QPalette::Highlight));
            painter.drawText(QRect(barStart + span + 5, y, 35, lineHeight),
                             Qt::AlignVCenter, QString::number(it.value()));
        }
    }

private:
    QAbstractItemModel *m_model;
};
