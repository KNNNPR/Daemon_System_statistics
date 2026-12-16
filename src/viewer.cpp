#include "Metrics.hpp"
#include <QApplication>
#include <QFile>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QStyle>
#include <QSystemTrayIcon>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <clocale>
#include <cstdio>

class Viewer : public QWidget {
    QFile log;
    QTableWidget *table = new QTableWidget(2, 5);
    QListWidget *events = new QListWidget;
    QLabel *status = new QLabel;
    QSystemTrayIcon tray;
    QList<Values> samples;
    qint64 offset = 0;

    void showRow(int row, const QString &name, const Values &values) {
        table->setItem(row, 0, new QTableWidgetItem(name));
        for (int i = 0; i < 4; ++i) {
            auto text = QString::number(values[i], 'f', i == 3 ? 3 : 2);
            auto cell = new QTableWidgetItem(text);
            cell->setTextAlignment(Qt::AlignCenter);
            table->setItem(row, i + 1, cell);
        }
        if (row < 2) {
            for (int col = 0; col < 5; ++col) {
                table->item(row, col)->setBackground(QColor("#e4f0ff"));
                table->item(row, col)->setForeground(QColor("#164b84"));
            }
        }
    }

    // Первые две строки таблицы содержат статистику по видимым замерам.
    void updateSummary() {
        if (samples.isEmpty())
            return;
        Values average{}, peak{};
        for (const auto &sample : samples) {
            for (int i = 0; i < 4; ++i) {
                average[i] += sample[i] / samples.size();
                peak[i] = std::max(peak[i], sample[i]);
            }
        }
        showRow(0, "Среднее", average);
        showRow(1, "Максимум", peak);
    }

    void addLine(const QByteArray &line, bool notify) {
        const auto text = QString::fromUtf8(line).trimmed();
        if (text.size() < 21)
            return;
        // Первые 19 символов — дата и время, затем пробел и запись.
        const auto message = line.mid(20);
        if (!message.startsWith("DATA ")) {
            auto item = new QListWidgetItem(text);
            if (message.startsWith("ALERT") || message.startsWith("ERROR")) {
                item->setBackground(QColor("#fff0df"));
                item->setForeground(QColor("#963b0e"));
            }
            events->insertItem(0, item);
            if (events->count() > 30)
                delete events->takeItem(30);
            if (notify && tray.isVisible())
                tray.showMessage(windowTitle(), text.mid(20));
            return;
        }

        Values v{};
        if (std::sscanf(message.constData(), "DATA CPU=%lf%% RAM=%lf%% DISK=%lf%% NET=%lfMiB/s",
                        &v[0], &v[1], &v[2], &v[3]) != 4)
            return;
        samples.prepend(v);
        table->insertRow(2);
        showRow(2, text.left(19), v);
        if (samples.size() > 60) {
            samples.removeLast();
            table->removeRow(table->rowCount() - 1);
        }
    }

    void refresh() {
        if (!log.open(QIODevice::ReadOnly)) {
            status->setText(log.errorString() + " — " + log.fileName());
            return;
        }
        if (log.size() < offset) {
            offset = 0;
            samples.clear();
            table->clearContents();
            table->setRowCount(2);
            events->clear();
        }
        // При открытии большого журнала читаем только его конец.
        const bool notify = offset > 0;
        if (log.size() - offset > 65536) {
            log.seek(log.size() - 65536);
            log.readLine();
        } else {
            log.seek(offset);
        }
        const auto oldOffset = offset;
        while (!log.atEnd()) {
            auto line = log.readLine();
            if (!line.endsWith('\n'))
                break; // Дождёмся конца записи.
            addLine(line, notify);
            offset = log.pos();
        }
        log.close();
        status->setText(samples.empty()
                            ? "Ожидание первого замера"
                            : QString("Последние замеры · %1 из 60").arg(samples.size()));
        if (offset != oldOffset)
            updateSummary();
    }

  public:
    explicit Viewer(const QString &path) : log(path) {
        setWindowTitle("Монитор ресурсов");
        resize(820, 600);
        setMinimumSize(680, 440);
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(18, 16, 18, 16);
        layout->setSpacing(10);
        events->setSpacing(2);
        auto title = new QLabel("Монитор ресурсов");
        title->setStyleSheet("font-size:22px; font-weight:600");
        layout->addWidget(title);
        layout->addWidget(status);
        table->setHorizontalHeaderLabels(
            {"Время", "CPU, %", "Память, %", "Диск /, %", "Сеть, МиБ/с"});
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
        table->setColumnWidth(0, 185);
        table->verticalHeader()->hide();
        table->setAlternatingRowColors(true);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setShowGrid(false);
        layout->addWidget(table, 3);
        layout->addWidget(new QLabel("<b>События и предупреждения</b>"));
        layout->addWidget(events, 1);
        auto fileName = new QLabel(path);
        fileName->setTextFormat(Qt::PlainText);
        fileName->setTextInteractionFlags(Qt::TextSelectableByMouse);
        fileName->setWordWrap(true);
        layout->addWidget(fileName);

        tray.setIcon(style()->standardIcon(QStyle::SP_ComputerIcon));
        if (QSystemTrayIcon::isSystemTrayAvailable())
            tray.show();
        auto timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, &Viewer::refresh);
        timer->start(1000);
        refresh();
    }
};

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C"); // В журнале дробная часть отделена точкой.
    Viewer viewer(app.arguments().value(1, "/var/log/resource-monitor/monitor.log"));
    viewer.show();
    return app.exec();
}
