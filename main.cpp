#include <QApplication>
#include <QMainWindow>
#include <QWidget>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QPushButton>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QTableWidget>
#include <QHeaderView>
#include <QMessageBox>
#include <QInputDialog>
#include <QFormLayout>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDateTime>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QStandardPaths>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QAbstractItemView>
#include <QStatusBar>
#include <QTimer>
#include <QFont>
#include <QRegularExpression>
#include <QVariant>

class EquipmentDialog : public QDialog {
public:
    QLineEdit *nameEdit, *categoryEdit, *descriptionEdit;
    QDoubleSpinBox *priceSpin;
    QSpinBox *stockSpin;

    EquipmentDialog(QWidget *parent = nullptr,
                    const QString &name = QString(),
                    const QString &category = QString(),
                    const QString &description = QString(),
                    double price = 0.0, int stock = 0)
        : QDialog(parent) {
        setWindowTitle(name.isEmpty() ? "Add equipment" : "Edit equipment");
        setMinimumWidth(380);

        auto *layout = new QVBoxLayout(this);
        auto *form = new QFormLayout();

        nameEdit = new QLineEdit(name);
        categoryEdit = new QLineEdit(category);
        descriptionEdit = new QLineEdit(description);

        priceSpin = new QDoubleSpinBox();
        priceSpin->setRange(0.01, 1000000000.0);
        priceSpin->setDecimals(2);
        priceSpin->setPrefix("MAD ");
        priceSpin->setValue(price > 0 ? price : 1.0);

        stockSpin = new QSpinBox();
        stockSpin->setRange(0, 1000000);
        stockSpin->setValue(stock);

        form->addRow("Equipment name:", nameEdit);
        form->addRow("Category:", categoryEdit);
        form->addRow("Description:", descriptionEdit);
        form->addRow("Unit price:", priceSpin);
        form->addRow("Quantity in stock:", stockSpin);
        layout->addLayout(form);

        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
        connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
            if (nameEdit->text().trimmed().isEmpty()) {
                QMessageBox::warning(this, "Missing name", "Enter an equipment name.");
                return;
            }
            if (categoryEdit->text().trimmed().isEmpty()) {
                QMessageBox::warning(this, "Missing category", "Enter a category.");
                return;
            }
            accept();
        });
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        layout->addWidget(buttons);
    }
};

class MainWindow : public QMainWindow {
    QSqlDatabase db;
    QStackedWidget *pages;
    QTableWidget *equipmentTable;
    QTableWidget *salesTable;
    QLineEdit *equipmentSearch;
    QComboBox *saleEquipment;
    QSpinBox *saleQuantity;
    QDoubleSpinBox *saleTotal;
    QLabel *equipmentCountLabel, *stockCountLabel, *inventoryValueLabel, *revenueLabel;
    QLabel *statusLabel;

public:
    MainWindow() {
        setWindowTitle("Equipment Management & Sales");
        resize(1180, 760);
        setMinimumSize(900, 600);

        if (!initializeDatabase()) {
            QMessageBox::critical(this, "Database error",
                "Could not initialize the local database:\n" + db.lastError().text());
            QTimer::singleShot(0, qApp, &QCoreApplication::quit);
            return;
        }

        buildInterface();
        refreshAll();
        statusBar()->showMessage("Ready  •  Data is stored locally on this computer");
    }

private:
    bool initializeDatabase() {
        const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (!QDir().mkpath(dataDir)) return false;

        db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName(dataDir + "/equipment_manager.sqlite");
        if (!db.open()) return false;

        QSqlQuery q;
        if (!q.exec("PRAGMA foreign_keys = ON")) return false;
        if (!q.exec("CREATE TABLE IF NOT EXISTS equipment ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "name TEXT NOT NULL, category TEXT NOT NULL, description TEXT,"
                    "price REAL NOT NULL CHECK(price >= 0), stock INTEGER NOT NULL CHECK(stock >= 0),"
                    "created_at TEXT NOT NULL)")) return false;
        if (!q.exec("CREATE TABLE IF NOT EXISTS sales ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "equipment_id INTEGER NOT NULL, equipment_name TEXT NOT NULL,"
                    "quantity INTEGER NOT NULL CHECK(quantity > 0), unit_price REAL NOT NULL,"
                    "total REAL NOT NULL, sold_at TEXT NOT NULL,"
                    "FOREIGN KEY(equipment_id) REFERENCES equipment(id))")) return false;
        return true;
    }

    QPushButton *navButton(const QString &text, int page) {
        auto *b = new QPushButton(text);
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumHeight(44);
        b->setStyleSheet(
            "QPushButton{background:transparent;color:#dbeafe;text-align:left;"
            "padding:10px 16px;border:0;border-radius:7px;font-size:14px;}"
            "QPushButton:hover{background:#263b59;}"
        );
        connect(b, &QPushButton::clicked, this, [this, page]() {
            pages->setCurrentIndex(page);
            refreshAll();
        });
        return b;
    }

    QWidget *makePageTitle(const QString &title, const QString &subtitle) {
        auto *w = new QWidget;
        auto *l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 8);
        auto *t = new QLabel(title);
        t->setObjectName("pageTitle");
        auto *s = new QLabel(subtitle);
        s->setObjectName("muted");
        l->addWidget(t);
        l->addWidget(s);
        return w;
    }

    void buildInterface() {
        auto *central = new QWidget;
        auto *root = new QHBoxLayout(central);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);

        auto *sidebar = new QWidget;
        sidebar->setFixedWidth(225);
        sidebar->setStyleSheet("background:#142238;");
        auto *side = new QVBoxLayout(sidebar);
        side->setContentsMargins(14, 22, 14, 18);
        side->setSpacing(8);

        auto *brand = new QLabel("EQUIPMANAGER");
        brand->setStyleSheet("color:white;font-size:19px;font-weight:800;padding:8px 7px 20px;");
        side->addWidget(brand);
        side->addWidget(navButton("▦   Dashboard", 0));
        side->addWidget(navButton("▤   Equipment", 1));
        side->addWidget(navButton("＄   New sale", 2));
        side->addWidget(navButton("☷   Sales history", 3));
        side->addStretch();
        auto *foot = new QLabel("LOCAL INVENTORY SYSTEM\nCurrency: MAD");
        foot->setStyleSheet("color:#91a4bd;font-size:11px;padding:8px;");
        side->addWidget(foot);

        pages = new QStackedWidget;
        pages->addWidget(buildDashboardPage());
        pages->addWidget(buildEquipmentPage());
        pages->addWidget(buildSalesPage());
        pages->addWidget(buildHistoryPage());

        root->addWidget(sidebar);
        root->addWidget(pages, 1);
        setCentralWidget(central);

        setStyleSheet(
            "QMainWindow{background:#f3f6fb;}"
            "QWidget{font-family:'Segoe UI',Arial;font-size:13px;color:#172033;}"
            "QLabel#pageTitle{font-size:26px;font-weight:750;color:#142238;}"
            "QLabel#muted{color:#718096;font-size:13px;}"
            "QLabel#metricValue{font-size:27px;font-weight:750;color:#142238;}"
            "QLabel#metricCaption{color:#718096;font-size:12px;}"
            "QFrame#metric{background:white;border:1px solid #e5eaf1;border-radius:12px;}"
            "QTableWidget{background:white;border:1px solid #e5eaf1;border-radius:9px;"
            "gridline-color:#edf1f6;selection-background-color:#dbeafe;selection-color:#142238;}"
            "QHeaderView::section{background:#f7f9fc;color:#526176;padding:10px;"
            "border:0;border-bottom:1px solid #e5eaf1;font-weight:650;}"
            "QLineEdit,QSpinBox,QDoubleSpinBox,QComboBox{background:white;border:1px solid #d7dfeb;"
            "border-radius:7px;padding:8px;min-height:20px;}"
            "QPushButton#primary{background:#2563eb;color:white;border:0;border-radius:7px;"
            "padding:10px 16px;font-weight:650;}"
            "QPushButton#primary:hover{background:#1d4ed8;}"
            "QPushButton#secondary{background:white;color:#26364d;border:1px solid #d7dfeb;"
            "border-radius:7px;padding:9px 14px;}"
            "QPushButton#danger{background:#fff1f2;color:#be123c;border:1px solid #fecdd3;"
            "border-radius:7px;padding:9px 14px;}"
        );
    }

    QFrame *metricCard(const QString &caption, QLabel **valueOut) {
        auto *card = new QFrame;
        card->setObjectName("metric");
        auto *l = new QVBoxLayout(card);
        l->setContentsMargins(18, 16, 18, 16);
        auto *c = new QLabel(caption);
        c->setObjectName("metricCaption");
        auto *v = new QLabel("0");
        v->setObjectName("metricValue");
        *valueOut = v;
        l->addWidget(c);
        l->addWidget(v);
        return card;
    }

    QWidget *buildDashboardPage() {
        auto *page = new QWidget;
        auto *l = new QVBoxLayout(page);
        l->setContentsMargins(30, 26, 30, 26);
        l->addWidget(makePageTitle("Dashboard", "Overview of your equipment inventory and sales performance"));

        auto *grid = new QGridLayout;
        grid->setSpacing(14);
        grid->addWidget(metricCard("Equipment types", &equipmentCountLabel), 0, 0);
        grid->addWidget(metricCard("Units in stock", &stockCountLabel), 0, 1);
        grid->addWidget(metricCard("Inventory value (MAD)", &inventoryValueLabel), 0, 2);
        grid->addWidget(metricCard("Total sales (MAD)", &revenueLabel), 0, 3);
        l->addLayout(grid);

        auto *note = new QFrame;
        note->setObjectName("metric");
        auto *nl = new QVBoxLayout(note);
        nl->setContentsMargins(20, 18, 20, 18);
        auto *h = new QLabel("Quick start");
        h->setStyleSheet("font-size:17px;font-weight:700;");
        auto *p = new QLabel("Add your equipment catalogue, then use New sale to record customer purchases. "
                             "Stock quantities and sales totals update automatically.");
        p->setWordWrap(true);
        p->setObjectName("muted");
        nl->addWidget(h);
        nl->addWidget(p);
        l->addSpacing(8);
        l->addWidget(note);
        l->addStretch();
        return page;
    }

    QWidget *buildEquipmentPage() {
        auto *page = new QWidget;
        auto *l = new QVBoxLayout(page);
        l->setContentsMargins(30, 26, 30, 26);
        l->addWidget(makePageTitle("Equipment", "Create and maintain your equipment catalogue"));

        auto *toolbar = new QHBoxLayout;
        equipmentSearch = new QLineEdit;
        equipmentSearch->setPlaceholderText("Search by name, category or ID...");
        connect(equipmentSearch, &QLineEdit::textChanged, this, &MainWindow::loadEquipment);
        auto *add = new QPushButton("+ Add equipment");
        add->setObjectName("primary");
        connect(add, &QPushButton::clicked, this, &MainWindow::addEquipment);
        auto *edit = new QPushButton("Edit selected");
        edit->setObjectName("secondary");
        connect(edit, &QPushButton::clicked, this, &MainWindow::editEquipment);
        auto *del = new QPushButton("Delete");
        del->setObjectName("danger");
        connect(del, &QPushButton::clicked, this, &MainWindow::deleteEquipment);
        toolbar->addWidget(equipmentSearch, 1);
        toolbar->addWidget(add);
        toolbar->addWidget(edit);
        toolbar->addWidget(del);
        l->addLayout(toolbar);

        equipmentTable = new QTableWidget;
        equipmentTable->setColumnCount(6);
        equipmentTable->setHorizontalHeaderLabels({"ID", "Name", "Category", "Unit price (MAD)", "Stock", "Description"});
        configureTable(equipmentTable);
        equipmentTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
        equipmentTable->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
        l->addWidget(equipmentTable, 1);
        return page;
    }

    QWidget *buildSalesPage() {
        auto *page = new QWidget;
        auto *l = new QVBoxLayout(page);
        l->setContentsMargins(30, 26, 30, 26);
        l->addWidget(makePageTitle("New sale", "Record a sale and automatically deduct the sold quantity"));

        auto *panel = new QFrame;
        panel->setObjectName("metric");
        panel->setMaximumWidth(650);
        auto *pl = new QVBoxLayout(panel);
        pl->setContentsMargins(22, 22, 22, 22);
        auto *form = new QFormLayout;
        saleEquipment = new QComboBox;
        saleQuantity = new QSpinBox;
        saleQuantity->setRange(1, 1000000);
        saleQuantity->setValue(1);
        saleTotal = new QDoubleSpinBox;
        saleTotal->setRange(0, 1000000000);
        saleTotal->setDecimals(2);
        saleTotal->setPrefix("MAD ");
        saleTotal->setReadOnly(true);
        form->addRow("Equipment:", saleEquipment);
        form->addRow("Quantity:", saleQuantity);
        form->addRow("Sale total:", saleTotal);
        pl->addLayout(form);
        auto *hint = new QLabel("The sale is saved with the current unit price. The stock is reduced only after the sale is confirmed.");
        hint->setWordWrap(true);
        hint->setObjectName("muted");
        pl->addWidget(hint);
        auto *complete = new QPushButton("Complete sale");
        complete->setObjectName("primary");
        connect(complete, &QPushButton::clicked, this, &MainWindow::completeSale);
        pl->addWidget(complete);
        connect(saleEquipment, &QComboBox::currentIndexChanged, this, &MainWindow::updateSaleTotal);
        connect(saleQuantity, &QSpinBox::valueChanged, this, &MainWindow::updateSaleTotal);
        l->addWidget(panel, 0, Qt::AlignLeft | Qt::AlignTop);
        l->addStretch();
        return page;
    }

    QWidget *buildHistoryPage() {
        auto *page = new QWidget;
        auto *l = new QVBoxLayout(page);
        l->setContentsMargins(30, 26, 30, 26);
        l->addWidget(makePageTitle("Sales history", "A record of completed transactions"));
        salesTable = new QTableWidget;
        salesTable->setColumnCount(6);
        salesTable->setHorizontalHeaderLabels({"Sale ID", "Equipment", "Quantity", "Unit price (MAD)", "Total (MAD)", "Date"});
        configureTable(salesTable);
        salesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
        salesTable->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
        l->addWidget(salesTable, 1);
        return page;
    }

    void configureTable(QTableWidget *table) {
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->verticalHeader()->setVisible(false);
        table->horizontalHeader()->setStretchLastSection(true);
        table->setAlternatingRowColors(true);
        table->setSortingEnabled(true);
    }

    int selectedEquipmentId() const {
        const int row = equipmentTable->currentRow();
        if (row < 0) return -1;
        return equipmentTable->item(row, 0)->text().toInt();
    }

    void addEquipment() {
        EquipmentDialog dlg(this);
        if (dlg.exec() != QDialog::Accepted) return;
        QSqlQuery q;
        q.prepare("INSERT INTO equipment(name,category,description,price,stock,created_at) VALUES(?,?,?,?,?,?)");
        q.addBindValue(dlg.nameEdit->text().trimmed());
        q.addBindValue(dlg.categoryEdit->text().trimmed());
        q.addBindValue(dlg.descriptionEdit->text().trimmed());
        q.addBindValue(dlg.priceSpin->value());
        q.addBindValue(dlg.stockSpin->value());
        q.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
        if (!q.exec()) showDbError("Could not add equipment", q.lastError());
        refreshAll();
    }

    void editEquipment() {
        const int id = selectedEquipmentId();
        if (id < 0) { QMessageBox::information(this, "Select equipment", "Select a row to edit."); return; }
        QSqlQuery q;
        q.prepare("SELECT name,category,description,price,stock FROM equipment WHERE id=?");
        q.addBindValue(id);
        if (!q.exec() || !q.next()) { showDbError("Could not load equipment", q.lastError()); return; }
        EquipmentDialog dlg(this, q.value(0).toString(), q.value(1).toString(),
                            q.value(2).toString(), q.value(3).toDouble(), q.value(4).toInt());
        if (dlg.exec() != QDialog::Accepted) return;
        QSqlQuery u;
        u.prepare("UPDATE equipment SET name=?,category=?,description=?,price=?,stock=? WHERE id=?");
        u.addBindValue(dlg.nameEdit->text().trimmed());
        u.addBindValue(dlg.categoryEdit->text().trimmed());
        u.addBindValue(dlg.descriptionEdit->text().trimmed());
        u.addBindValue(dlg.priceSpin->value());
        u.addBindValue(dlg.stockSpin->value());
        u.addBindValue(id);
        if (!u.exec()) showDbError("Could not update equipment", u.lastError());
        refreshAll();
    }

    void deleteEquipment() {
        const int id = selectedEquipmentId();
        if (id < 0) { QMessageBox::information(this, "Select equipment", "Select a row to delete."); return; }
        QSqlQuery check;
        check.prepare("SELECT COUNT(*) FROM sales WHERE equipment_id=?");
        check.addBindValue(id);
        if (!check.exec() || !check.next()) { showDbError("Could not check sales", check.lastError()); return; }
        if (check.value(0).toInt() > 0) {
            QMessageBox::warning(this, "Cannot delete",
                "This equipment has sales records. Keep it in the catalogue so the sales history remains consistent.");
            return;
        }
        if (QMessageBox::question(this, "Delete equipment", "Delete the selected equipment?") != QMessageBox::Yes) return;
        QSqlQuery q;
        q.prepare("DELETE FROM equipment WHERE id=?");
        q.addBindValue(id);
        if (!q.exec()) showDbError("Could not delete equipment", q.lastError());
        refreshAll();
    }

    void completeSale() {
        const int id = saleEquipment->currentData().toInt();
        const int qty = saleQuantity->value();
        if (id <= 0) { QMessageBox::warning(this, "No equipment", "Add equipment with stock before recording a sale."); return; }

        if (!db.transaction()) { QMessageBox::critical(this, "Database error", "Could not start sale transaction."); return; }

        QSqlQuery find;
        find.prepare("SELECT name,price,stock FROM equipment WHERE id=?");
        find.addBindValue(id);
        if (!find.exec() || !find.next()) {
            db.rollback();
            QMessageBox::critical(this, "Sale failed", "Could not find the selected equipment.");
            return;
        }
        const QString name = find.value(0).toString();
        const double price = find.value(1).toDouble();
        const int stock = find.value(2).toInt();
        if (qty > stock) {
            db.rollback();
            QMessageBox::warning(this, "Insufficient stock",
                QString("Only %1 unit(s) are available.").arg(stock));
            return;
        }

        QSqlQuery update;
        update.prepare("UPDATE equipment SET stock=stock-? WHERE id=? AND stock>=?");
        update.addBindValue(qty);
        update.addBindValue(id);
        update.addBindValue(qty);
        if (!update.exec() || update.numRowsAffected() != 1) {
            db.rollback();
            showDbError("Could not update stock", update.lastError());
            return;
        }

        QSqlQuery insert;
        insert.prepare("INSERT INTO sales(equipment_id,equipment_name,quantity,unit_price,total,sold_at) VALUES(?,?,?,?,?,?)");
        insert.addBindValue(id);
        insert.addBindValue(name);
        insert.addBindValue(qty);
        insert.addBindValue(price);
        insert.addBindValue(price * qty);
        insert.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
        if (!insert.exec()) {
            db.rollback();
            showDbError("Could not save sale", insert.lastError());
            return;
        }

        if (!db.commit()) {
            db.rollback();
            QMessageBox::critical(this, "Sale failed", "Could not commit the sale to the database.");
            return;
        }

        QMessageBox::information(this, "Sale completed",
            QString("Sale recorded successfully.\n%1 × %2\nTotal: MAD %3")
                .arg(qty).arg(name).arg(price * qty, 0, 'f', 2));
        saleQuantity->setValue(1);
        refreshAll();
    }

    void updateSaleTotal() {
        const int id = saleEquipment ? saleEquipment->currentData().toInt() : -1;
        QSqlQuery q;
        q.prepare("SELECT price FROM equipment WHERE id=?");
        q.addBindValue(id);
        double price = 0;
        if (q.exec() && q.next()) price = q.value(0).toDouble();
        if (saleTotal) saleTotal->setValue(price * (saleQuantity ? saleQuantity->value() : 1));
    }

    void loadEquipment() {
        if (!equipmentTable) return;
        const QString filter = equipmentSearch->text().trimmed();
        QSqlQuery q;
        q.prepare("SELECT id,name,category,price,stock,description FROM equipment "
                  "WHERE CAST(id AS TEXT) LIKE ? OR name LIKE ? OR category LIKE ? ORDER BY id DESC");
        const QString like = "%" + filter + "%";
        q.addBindValue(like); q.addBindValue(like); q.addBindValue(like);
        if (!q.exec()) { showDbError("Could not load equipment", q.lastError()); return; }

        equipmentTable->setSortingEnabled(false);
        equipmentTable->setRowCount(0);
        while (q.next()) {
            const int row = equipmentTable->rowCount();
            equipmentTable->insertRow(row);
            for (int col = 0; col < 6; ++col) {
                QString value = q.value(col).toString();
                if (col == 3) value = QString::number(q.value(col).toDouble(), 'f', 2);
                auto *item = new QTableWidgetItem(value);
                if (col == 0 || col == 3 || col == 4) item->setTextAlignment(Qt::AlignCenter);
                equipmentTable->setItem(row, col, item);
            }
        }
        equipmentTable->setSortingEnabled(true);
    }

    void loadSales() {
        if (!salesTable) return;
        QSqlQuery q("SELECT id,equipment_name,quantity,unit_price,total,sold_at FROM sales ORDER BY id DESC");
        if (!q.exec()) { showDbError("Could not load sales", q.lastError()); return; }
        salesTable->setSortingEnabled(false);
        salesTable->setRowCount(0);
        while (q.next()) {
            const int row = salesTable->rowCount();
            salesTable->insertRow(row);
            for (int col = 0; col < 6; ++col) {
                QString value = q.value(col).toString();
                if (col == 3 || col == 4) value = QString::number(q.value(col).toDouble(), 'f', 2);
                if (col == 5) {
                    QDateTime dt = QDateTime::fromString(value, Qt::ISODate);
                    if (dt.isValid()) value = dt.toString("yyyy-MM-dd HH:mm");
                }
                salesTable->setItem(row, col, new QTableWidgetItem(value));
            }
        }
        salesTable->setSortingEnabled(true);
    }

    void refreshDashboard() {
        QSqlQuery q;
        q.exec("SELECT COUNT(*),COALESCE(SUM(stock),0),COALESCE(SUM(price*stock),0) FROM equipment");
        if (q.next()) {
            equipmentCountLabel->setText(q.value(0).toString());
            stockCountLabel->setText(q.value(1).toString());
            inventoryValueLabel->setText(QString::number(q.value(2).toDouble(), 'f', 2));
        }
        q.exec("SELECT COALESCE(SUM(total),0) FROM sales");
        if (q.next()) revenueLabel->setText(QString::number(q.value(0).toDouble(), 'f', 2));
    }

    void refreshSaleChoices() {
        if (!saleEquipment) return;
        const int previous = saleEquipment->currentData().toInt();
        saleEquipment->clear();
        QSqlQuery q("SELECT id,name,stock,price FROM equipment WHERE stock>0 ORDER BY name");
        while (q.next()) {
            const QString label = QString("%1  •  %2 in stock  •  MAD %3")
                .arg(q.value(1).toString()).arg(q.value(2).toInt())
                .arg(q.value(3).toDouble(), 0, 'f', 2);
            saleEquipment->addItem(label, q.value(0));
        }
        const int idx = saleEquipment->findData(previous);
        if (idx >= 0) saleEquipment->setCurrentIndex(idx);
        updateSaleTotal();
    }

    void refreshAll() {
        refreshDashboard();
        loadEquipment();
        loadSales();
        refreshSaleChoices();
    }

    void showDbError(const QString &title, const QSqlError &error) {
        QMessageBox::critical(this, title, error.text());
    }
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("EquipmentManager");
    QApplication::setOrganizationName("EquipmentManager");
    MainWindow window;
    window.show();
    return app.exec();
}
