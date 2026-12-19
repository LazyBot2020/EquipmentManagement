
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
#include <QFormLayout>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDateTime>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QStandardPaths>
#include <QDir>
#include <QFrame>
#include <QAbstractItemView>
#include <QStatusBar>
#include <QTimer>
#include <QVariant>
#include <QVector>
#include <QDate>
#include <QGuiApplication>
#include <QStyleHints>
#include <QPalette>
#include <QGroupBox>
#include <QAbstractButton>
#include <functional>

struct CartItem {
    int equipmentId;
    QString name;
    int quantity;
    double unitPrice;
};

class EquipmentDialog : public QDialog {
public:
    QLineEdit *nameEdit;
    QLineEdit *categoryEdit;
    QLineEdit *descriptionEdit;
    QDoubleSpinBox *priceSpin;
    QSpinBox *stockSpin;

    EquipmentDialog(QWidget *parent = nullptr,
                    const QString &name = QString(),
                    const QString &category = QString(),
                    const QString &description = QString(),
                    double price = 0.0,
                    int stock = 0)
        : QDialog(parent) {

        setWindowTitle(name.isEmpty() ? "Add equipment" : "Edit equipment");
        setMinimumWidth(380);

        auto *layout = new QVBoxLayout(this);
        auto *form = new QFormLayout;

        nameEdit = new QLineEdit(name);
        categoryEdit = new QLineEdit(category);
        descriptionEdit = new QLineEdit(description);

        priceSpin = new QDoubleSpinBox;
        priceSpin->setRange(0.01, 1000000000.0);
        priceSpin->setDecimals(2);
        priceSpin->setPrefix("MAD ");
        priceSpin->setValue(price > 0 ? price : 1.0);

        stockSpin = new QSpinBox;
        stockSpin->setRange(0, 1000000);
        stockSpin->setValue(stock);

        form->addRow("Equipment name:", nameEdit);
        form->addRow("Category:", categoryEdit);
        form->addRow("Description:", descriptionEdit);
        form->addRow("Unit price:", priceSpin);
        form->addRow("Quantity in stock:", stockSpin);

        layout->addLayout(form);

        auto *buttons = new QDialogButtonBox(
            QDialogButtonBox::Save | QDialogButtonBox::Cancel);

        connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
            if (nameEdit->text().trimmed().isEmpty()) {
                QMessageBox::warning(this, "Missing name",
                                     "Enter an equipment name.");
                return;
            }

            if (categoryEdit->text().trimmed().isEmpty()) {
                QMessageBox::warning(this, "Missing category",
                                     "Enter a category.");
                return;
            }

            accept();
        });

        connect(buttons, &QDialogButtonBox::rejected,
                this, &QDialog::reject);

        layout->addWidget(buttons);
    }
};

class MainWindow : public QMainWindow {
    QSqlDatabase db;

    QStackedWidget *pages = nullptr;

    QTableWidget *equipmentTable = nullptr;
    QTableWidget *salesTable = nullptr;
    QTableWidget *purchaseHistoryTable = nullptr;

    QLineEdit *equipmentSearch = nullptr;

    QComboBox *saleEquipment = nullptr;
    QSpinBox *saleQuantity = nullptr;

    QComboBox *filterDay = nullptr;
    QComboBox *filterMonth = nullptr;
    QComboBox *filterYear = nullptr;

    QLabel *equipmentCountLabel = nullptr;
    QLabel *stockCountLabel = nullptr;
    QLabel *inventoryValueLabel = nullptr;
    QLabel *revenueLabel = nullptr;

    QVector<CartItem> cart;

    QWidget *sidebar = nullptr;

public:
    MainWindow() {
        setWindowTitle("Equipment Management & Sales");
        resize(1180, 760);
        setMinimumSize(900, 600);

        if (!initializeDatabase()) {
            QMessageBox::critical(
                this,
                "Database error",
                "Could not initialize the local database:\n"
                    + db.lastError().text());

            QTimer::singleShot(0, qApp, &QCoreApplication::quit);
            return;
        }

        buildInterface();
        applyTheme();
        refreshAll();

        statusBar()->showMessage(
            "Ready  |  Data is stored locally on this computer");

        connect(QGuiApplication::styleHints(),
                &QStyleHints::colorSchemeChanged,
                this,
                [this](Qt::ColorScheme) {
                    applyTheme();
                });
    }

private:

    bool initializeDatabase() {
        const QString dataDir =
            QStandardPaths::writableLocation(
                QStandardPaths::AppDataLocation);

        if (!QDir().mkpath(dataDir))
            return false;

        db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName(dataDir + "/equipment_manager.sqlite");

        if (!db.open())
            return false;

        QSqlQuery q;

        if (!q.exec("PRAGMA foreign_keys = ON"))
            return false;

        if (!q.exec(
            "CREATE TABLE IF NOT EXISTS equipment ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "name TEXT NOT NULL,"
            "category TEXT NOT NULL,"
            "description TEXT,"
            "price REAL NOT NULL CHECK(price >= 0),"
            "stock INTEGER NOT NULL CHECK(stock >= 0),"
            "created_at TEXT NOT NULL)")) {
            return false;
        }

        if (!q.exec(
            "CREATE TABLE IF NOT EXISTS sales ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "equipment_id INTEGER NOT NULL,"
            "equipment_name TEXT NOT NULL,"
            "quantity INTEGER NOT NULL CHECK(quantity > 0),"
            "unit_price REAL NOT NULL,"
            "total REAL NOT NULL,"
            "sold_at TEXT NOT NULL,"
            "FOREIGN KEY(equipment_id) REFERENCES equipment(id))")) {
            return false;
        }

        if (!q.exec(
            "CREATE TABLE IF NOT EXISTS purchases ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "total REAL NOT NULL,"
            "purchased_at TEXT NOT NULL)")) {
            return false;
        }

        // Check whether the existing sales table already has purchase_id.
        bool hasPurchaseId = false;

        if (!q.exec("PRAGMA table_info(sales)"))
            return false;

        while (q.next()) {
            if (q.value("name").toString() == "purchase_id")
                hasPurchaseId = true;
        }

        if (!hasPurchaseId) {
            if (!q.exec(
                "ALTER TABLE sales ADD COLUMN purchase_id INTEGER")) {
                return false;
            }
        }

        // Preserve old sales by turning each old sale into its own purchase.
        if (!db.transaction())
            return false;

        QSqlQuery oldSales;
        if (!oldSales.exec(
            "SELECT id,total,sold_at FROM sales "
            "WHERE purchase_id IS NULL")) {
            db.rollback();
            return false;
        }

        QSqlQuery insertPurchase;
        insertPurchase.prepare(
            "INSERT INTO purchases(total,purchased_at) VALUES(?,?)");

        QSqlQuery updateSale;
        updateSale.prepare(
            "UPDATE sales SET purchase_id=? WHERE id=?");

        while (oldSales.next()) {
            const int saleId = oldSales.value(0).toInt();
            const double total = oldSales.value(1).toDouble();
            const QString date = oldSales.value(2).toString();

            insertPurchase.bindValue(0, total);
            insertPurchase.bindValue(1, date);

            if (!insertPurchase.exec()) {
                db.rollback();
                return false;
            }

            const int purchaseId =
                insertPurchase.lastInsertId().toInt();

            updateSale.bindValue(0, purchaseId);
            updateSale.bindValue(1, saleId);

            if (!updateSale.exec()) {
                db.rollback();
                return false;
            }

            insertPurchase.finish();
            updateSale.finish();
        }

        if (!db.commit()) {
            db.rollback();
            return false;
        }

        return true;
    }

    void applyTheme() {
        const bool dark =
            QGuiApplication::styleHints()->colorScheme()
            == Qt::ColorScheme::Dark;

        const QString background = dark ? "#171c26" : "#f3f6fb";
        const QString panel = dark ? "#222b38" : "#ffffff";
        const QString text = dark ? "#edf2f7" : "#172033";
        const QString muted = dark ? "#a0aec0" : "#718096";
        const QString border = dark ? "#3a4657" : "#e5eaf1";
        const QString input = dark ? "#18212e" : "#ffffff";
        const QString header = dark ? "#293647" : "#f7f9fc";
        const QString selection = dark ? "#34547c" : "#dbeafe";
        const QString buttonText = dark ? "#edf2f7" : "#26364d";

        QPalette palette = QApplication::palette();

        palette.setColor(QPalette::Window,
                         QColor(background));
        palette.setColor(QPalette::WindowText,
                         QColor(text));
        palette.setColor(QPalette::Base,
                         QColor(input));
        palette.setColor(QPalette::AlternateBase,
                         QColor(panel));
        palette.setColor(QPalette::Text,
                         QColor(text));
        palette.setColor(QPalette::Button,
                         QColor(panel));
        palette.setColor(QPalette::ButtonText,
                         QColor(text));
        palette.setColor(QPalette::Highlight,
                         QColor(selection));
        palette.setColor(QPalette::HighlightedText,
                         QColor(text));

        QApplication::setPalette(palette);

        const QString style =
            "QMainWindow{background:" + background + ";}"
            "QWidget{font-family:'Segoe UI',Arial;font-size:13px;color:"
                + text + ";}"

            "QLabel#pageTitle{font-size:26px;font-weight:750;color:"
                + text + ";}"

            "QLabel#muted{color:" + muted + ";font-size:13px;}"

            "QLabel#metricValue{font-size:27px;font-weight:750;color:"
                + text + ";}"

            "QLabel#metricCaption{color:" + muted + ";font-size:12px;}"

            "QFrame#metric{background:" + panel +
                ";border:1px solid " + border +
                ";border-radius:12px;}"

            "QTableWidget{background:" + panel +
                ";color:" + text +
                ";border:1px solid " + border +
                ";border-radius:9px;gridline-color:" + border +
                ";selection-background-color:" + selection +
                ";selection-color:" + text + ";}"

            "QTableWidget::item{padding:5px;}"

            "QHeaderView::section{background:" + header +
                ";color:" + text +
                ";padding:10px;border:0;border-bottom:1px solid "
                + border + ";font-weight:650;}"

            "QLineEdit,QSpinBox,QDoubleSpinBox,QComboBox{background:"
                + input + ";color:" + text +
                ";border:1px solid " + border +
                ";border-radius:7px;padding:8px;min-height:20px;}"

            "QComboBox QAbstractItemView{background:" + panel +
                ";color:" + text + ";selection-background-color:"
                + selection + ";}"

            "QPushButton#primary{background:#2563eb;color:white;"
                "border:0;border-radius:7px;padding:10px 16px;"
                "font-weight:650;}"

            "QPushButton#primary:hover{background:#1d4ed8;}"

            "QPushButton#secondary{background:" + panel +
                ";color:" + buttonText +
                ";border:1px solid " + border +
                ";border-radius:7px;padding:9px 14px;}"

            "QPushButton#danger{background:"
                + (dark ? "#482630" : "#fff1f2") +
                ";color:" + (dark ? "#feb2b2" : "#be123c") +
                ";border:1px solid "
                + (dark ? "#743b4c" : "#fecdd3") +
                ";border-radius:7px;padding:9px 14px;}"

            "QPushButton#navButton{background:transparent;"
                "color:" + (dark ? "#e2e8f0" : "#dbeafe") +
                ";text-align:left;padding:10px 16px;border:0;"
                "border-radius:7px;font-size:14px;}"

            "QPushButton#navButton:hover{background:"
                + (dark ? "#35445a" : "#263b59") + ";}"

            "QWidget#sidebar{background:"
                + (dark ? "#101722" : "#142238") + ";}"

            "QLabel#brand{color:white;font-size:19px;"
                "font-weight:800;padding:8px 7px 20px;}"

            "QLabel#footer{color:#91a4bd;font-size:11px;padding:8px;}";

        setStyleSheet(style);
    }

    QPushButton *navButton(const QString &text, int page) {
        auto *button = new QPushButton(text);

        button->setObjectName("navButton");
        button->setCursor(Qt::PointingHandCursor);
        button->setMinimumHeight(44);

        connect(button, &QPushButton::clicked, this, [this, page]() {
            pages->setCurrentIndex(page);
            refreshAll();
        });

        return button;
    }

    QWidget *makePageTitle(const QString &title,
                           const QString &subtitle) {
        auto *widget = new QWidget;
        auto *layout = new QVBoxLayout(widget);

        layout->setContentsMargins(0, 0, 0, 8);

        auto *titleLabel = new QLabel(title);
        titleLabel->setObjectName("pageTitle");

        auto *subtitleLabel = new QLabel(subtitle);
        subtitleLabel->setObjectName("muted");

        layout->addWidget(titleLabel);
        layout->addWidget(subtitleLabel);

        return widget;
    }

    void buildInterface() {
        auto *central = new QWidget;
        auto *root = new QHBoxLayout(central);

        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);

        sidebar = new QWidget;
        sidebar->setObjectName("sidebar");
        sidebar->setFixedWidth(225);

        auto *side = new QVBoxLayout(sidebar);
        side->setContentsMargins(14, 22, 14, 18);
        side->setSpacing(8);

        auto *brand = new QLabel("EQUIPMANAGER");
        brand->setObjectName("brand");

        side->addWidget(brand);
        side->addWidget(navButton("▦   Dashboard", 0));
        side->addWidget(navButton("▤   Equipment", 1));
        side->addWidget(navButton("＋   New sale", 2));
        side->addWidget(navButton("☷   Sales history", 3));
        side->addStretch();

        auto *footer = new QLabel(
            "LOCAL INVENTORY SYSTEM\nCurrency: MAD");

        footer->setObjectName("footer");
        side->addWidget(footer);

        pages = new QStackedWidget;

        pages->addWidget(buildDashboardPage());
        pages->addWidget(buildEquipmentPage());
        pages->addWidget(buildSalesPage());
        pages->addWidget(buildHistoryPage());

        root->addWidget(sidebar);
        root->addWidget(pages, 1);

        setCentralWidget(central);
    }

    QFrame *metricCard(const QString &caption, QLabel **valueOut) {
        auto *card = new QFrame;
        card->setObjectName("metric");

        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(18, 16, 18, 16);

        auto *captionLabel = new QLabel(caption);
        captionLabel->setObjectName("metricCaption");

        auto *valueLabel = new QLabel("0");
        valueLabel->setObjectName("metricValue");

        *valueOut = valueLabel;

        layout->addWidget(captionLabel);
        layout->addWidget(valueLabel);

        return card;
    }

    QWidget *buildDashboardPage() {
        auto *page = new QWidget;
        auto *layout = new QVBoxLayout(page);

        layout->setContentsMargins(30, 26, 30, 26);

        layout->addWidget(makePageTitle(
            "Dashboard",
            "Overview of your equipment inventory and sales performance"));

        auto *grid = new QGridLayout;
        grid->setSpacing(14);

        grid->addWidget(
            metricCard("Equipment types", &equipmentCountLabel), 0, 0);

        grid->addWidget(
            metricCard("Units in stock", &stockCountLabel), 0, 1);

        grid->addWidget(
            metricCard("Inventory value (MAD)", &inventoryValueLabel), 0, 2);

        grid->addWidget(
            metricCard("Total sales (MAD)", &revenueLabel), 0, 3);

        layout->addLayout(grid);
        layout->addSpacing(15);

        auto *historyTitle = new QLabel("Purchase History");
        historyTitle->setStyleSheet(
            "font-size:18px;font-weight:700;");

        layout->addWidget(historyTitle);

        auto *filters = new QHBoxLayout;

        filterDay = new QComboBox;
        filterMonth = new QComboBox;
        filterYear = new QComboBox;

        filterDay->addItem("All days", 0);

        for (int day = 1; day <= 31; ++day)
            filterDay->addItem(QString::number(day), day);

        filterMonth->addItem("All months", 0);

        const QStringList months = {
            "January", "February", "March", "April",
            "May", "June", "July", "August",
            "September", "October", "November", "December"
        };

        for (int i = 0; i < months.size(); ++i)
            filterMonth->addItem(months[i], i + 1);

        filterYear->addItem("All years", 0);

        const int currentYear = QDate::currentDate().year();

        for (int year = currentYear; year >= currentYear - 20; --year)
            filterYear->addItem(QString::number(year), year);

        filterDay->setCurrentIndex(0);
        filterMonth->setCurrentIndex(QDate::currentDate().month());
        filterYear->setCurrentIndex(1);

        filters->addWidget(new QLabel("Day:"));
        filters->addWidget(filterDay);
        filters->addWidget(new QLabel("Month:"));
        filters->addWidget(filterMonth);
        filters->addWidget(new QLabel("Year:"));
        filters->addWidget(filterYear);
        filters->addStretch();

        layout->addLayout(filters);

        purchaseHistoryTable = new QTableWidget;
        purchaseHistoryTable->setColumnCount(5);

        purchaseHistoryTable->setHorizontalHeaderLabels({
            "Purchase ID",
            "Equipment",
            "Total quantity",
            "Total (MAD)",
            "Date"
        });

        configureTable(purchaseHistoryTable);

        purchaseHistoryTable->horizontalHeader()
            ->setSectionResizeMode(1, QHeaderView::Stretch);

        layout->addWidget(purchaseHistoryTable, 1);

        connect(filterDay,
                &QComboBox::currentIndexChanged,
                this,
                &MainWindow::loadDashboardPurchases);

        connect(filterMonth,
                &QComboBox::currentIndexChanged,
                this,
                &MainWindow::loadDashboardPurchases);

        connect(filterYear,
                &QComboBox::currentIndexChanged,
                this,
                &MainWindow::loadDashboardPurchases);

        return page;
    }

    QWidget *buildEquipmentPage() {
        auto *page = new QWidget;
        auto *layout = new QVBoxLayout(page);

        layout->setContentsMargins(30, 26, 30, 26);

        layout->addWidget(makePageTitle(
            "Equipment",
            "Create and maintain your equipment catalogue"));

        auto *toolbar = new QHBoxLayout;

        equipmentSearch = new QLineEdit;
        equipmentSearch->setPlaceholderText(
            "Search by name, category or ID...");

        connect(equipmentSearch,
                &QLineEdit::textChanged,
                this,
                &MainWindow::loadEquipment);

        auto *add = new QPushButton("+ Add equipment");
        add->setObjectName("primary");

        connect(add, &QPushButton::clicked,
                this, &MainWindow::addEquipment);

        auto *edit = new QPushButton("Edit selected");
        edit->setObjectName("secondary");

        connect(edit, &QPushButton::clicked,
                this, &MainWindow::editEquipment);

        auto *del = new QPushButton("Delete");
        del->setObjectName("danger");

        connect(del, &QPushButton::clicked,
                this, &MainWindow::deleteEquipment);

        toolbar->addWidget(equipmentSearch, 1);
        toolbar->addWidget(add);
        toolbar->addWidget(edit);
        toolbar->addWidget(del);

        layout->addLayout(toolbar);

        equipmentTable = new QTableWidget;
        equipmentTable->setColumnCount(6);

        equipmentTable->setHorizontalHeaderLabels({
            "ID", "Name", "Category",
            "Unit price (MAD)", "Stock", "Description"
        });

        configureTable(equipmentTable);

        equipmentTable->horizontalHeader()
            ->setSectionResizeMode(1, QHeaderView::Stretch);

        equipmentTable->horizontalHeader()
            ->setSectionResizeMode(5, QHeaderView::Stretch);

        layout->addWidget(equipmentTable, 1);

        return page;
    }

    QWidget *buildSalesPage() {
        auto *page = new QWidget;
        auto *layout = new QVBoxLayout(page);

        layout->setContentsMargins(30, 26, 30, 26);

        auto *heading = new QHBoxLayout;

        heading->addWidget(makePageTitle(
            "New sale",
            "Add equipment to a purchase before confirming it"));

        auto *addItem = new QPushButton("+ Add item");
        addItem->setObjectName("primary");

        connect(addItem, &QPushButton::clicked,
                this, &MainWindow::addCartItem);

        heading->addWidget(addItem, 0, Qt::AlignTop);

        layout->addLayout(heading);

        auto *panel = new QFrame;
        panel->setObjectName("metric");
        panel->setMaximumWidth(650);

        auto *panelLayout = new QVBoxLayout(panel);
        panelLayout->setContentsMargins(22, 22, 22, 22);

        auto *form = new QFormLayout;

        saleEquipment = new QComboBox;

        saleQuantity = new QSpinBox;
        saleQuantity->setRange(1, 1000000);
        saleQuantity->setValue(1);

        form->addRow("Equipment:", saleEquipment);
        form->addRow("Quantity:", saleQuantity);

        panelLayout->addLayout(form);

        auto *hint = new QLabel(
            "Choose equipment and quantity, then click Add item. "
            "You can add multiple different items to the same purchase.");

        hint->setWordWrap(true);
        hint->setObjectName("muted");

        panelLayout->addWidget(hint);

        auto *view = new QPushButton("View");
        view->setObjectName("primary");

        connect(view, &QPushButton::clicked,
                this, &MainWindow::viewCart);

        panelLayout->addWidget(view);

        layout->addWidget(panel, 0, Qt::AlignLeft | Qt::AlignTop);
        layout->addStretch();

        return page;
    }

    QWidget *buildHistoryPage() {
        auto *page = new QWidget;
        auto *layout = new QVBoxLayout(page);

        layout->setContentsMargins(30, 26, 30, 26);

        layout->addWidget(makePageTitle(
            "Sales history",
            "A record of completed purchases"));

        salesTable = new QTableWidget;
        salesTable->setColumnCount(5);

        salesTable->setHorizontalHeaderLabels({
            "Purchase ID",
            "Equipment",
            "Total quantity",
            "Total (MAD)",
            "Date"
        });

        configureTable(salesTable);

        salesTable->horizontalHeader()
            ->setSectionResizeMode(1, QHeaderView::Stretch);

        salesTable->horizontalHeader()
            ->setSectionResizeMode(4, QHeaderView::Stretch);

        layout->addWidget(salesTable, 1);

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

        if (row < 0)
            return -1;

        return equipmentTable->item(row, 0)->text().toInt();
    }

    void addEquipment() {
        EquipmentDialog dlg(this);

        if (dlg.exec() != QDialog::Accepted)
            return;

        QSqlQuery q;

        q.prepare(
            "INSERT INTO equipment"
            "(name,category,description,price,stock,created_at)"
            " VALUES(?,?,?,?,?,?)");

        q.addBindValue(dlg.nameEdit->text().trimmed());
        q.addBindValue(dlg.categoryEdit->text().trimmed());
        q.addBindValue(dlg.descriptionEdit->text().trimmed());
        q.addBindValue(dlg.priceSpin->value());
        q.addBindValue(dlg.stockSpin->value());
        q.addBindValue(
            QDateTime::currentDateTime().toString(Qt::ISODate));

        if (!q.exec()) {
            showDbError("Could not add equipment", q.lastError());
            return;
        }

        refreshAll();
    }

    void editEquipment() {
        const int id = selectedEquipmentId();

        if (id < 0) {
            QMessageBox::information(
                this, "Select equipment",
                "Select a row to edit.");
            return;
        }

        QSqlQuery q;
        q.prepare(
            "SELECT name,category,description,price,stock "
            "FROM equipment WHERE id=?");

        q.addBindValue(id);

        if (!q.exec() || !q.next()) {
            showDbError("Could not load equipment", q.lastError());
            return;
        }

        EquipmentDialog dlg(
            this,
            q.value(0).toString(),
            q.value(1).toString(),
            q.value(2).toString(),
            q.value(3).toDouble(),
            q.value(4).toInt());

        if (dlg.exec() != QDialog::Accepted)
            return;

        QSqlQuery update;

        update.prepare(
            "UPDATE equipment SET "
            "name=?,category=?,description=?,price=?,stock=? "
            "WHERE id=?");

        update.addBindValue(dlg.nameEdit->text().trimmed());
        update.addBindValue(dlg.categoryEdit->text().trimmed());
        update.addBindValue(dlg.descriptionEdit->text().trimmed());
        update.addBindValue(dlg.priceSpin->value());
        update.addBindValue(dlg.stockSpin->value());
        update.addBindValue(id);

        if (!update.exec()) {
            showDbError("Could not update equipment",
                        update.lastError());
            return;
        }

        refreshAll();
    }

    void deleteEquipment() {
        const int id = selectedEquipmentId();

        if (id < 0) {
            QMessageBox::information(
                this, "Select equipment",
                "Select a row to delete.");
            return;
        }

        QSqlQuery check;
        check.prepare(
            "SELECT COUNT(*) FROM sales WHERE equipment_id=?");

        check.addBindValue(id);

        if (!check.exec() || !check.next()) {
            showDbError("Could not check sales", check.lastError());
            return;
        }

        if (check.value(0).toInt() > 0) {
            QMessageBox::warning(
                this,
                "Cannot delete",
                "This equipment has sales records. "
                "Keep it in the catalogue so the sales history "
                "remains consistent.");
            return;
        }

        if (QMessageBox::question(
                this,
                "Delete equipment",
                "Delete the selected equipment?")
            != QMessageBox::Yes) {
            return;
        }

        QSqlQuery q;
        q.prepare("DELETE FROM equipment WHERE id=?");
        q.addBindValue(id);

        if (!q.exec()) {
            showDbError("Could not delete equipment", q.lastError());
            return;
        }

        refreshAll();
    }

    void addCartItem() {
        const int id = saleEquipment->currentData().toInt();
        const int quantity = saleQuantity->value();

        if (id <= 0) {
            QMessageBox::warning(
                this,
                "No equipment",
                "Add equipment with stock before recording a purchase.");
            return;
        }

        QSqlQuery q;
        q.prepare(
            "SELECT name,price,stock FROM equipment WHERE id=?");

        q.addBindValue(id);

        if (!q.exec() || !q.next()) {
            showDbError("Could not load equipment", q.lastError());
            return;
        }

        const QString name = q.value(0).toString();
        const double price = q.value(1).toDouble();
        const int stock = q.value(2).toInt();

        int alreadyInCart = 0;

        for (const CartItem &item : cart) {
            if (item.equipmentId == id)
                alreadyInCart += item.quantity;
        }

        if (quantity + alreadyInCart > stock) {
            QMessageBox::warning(
                this,
                "Insufficient stock",
                QString("Only %1 unit(s) are available. "
                        "%2 already in the cart.")
                    .arg(stock)
                    .arg(alreadyInCart));
            return;
        }

        bool found = false;

        for (CartItem &item : cart) {
            if (item.equipmentId == id) {
                item.quantity += quantity;
                item.unitPrice = price;
                found = true;
                break;
            }
        }

        if (!found) {
            cart.append({
                id,
                name,
                quantity,
                price
            });
        }

        saleQuantity->setValue(1);

        statusBar()->showMessage(
            QString("%1 added to the purchase.")
                .arg(name),
            4000);
    }

    void viewCart() {
        if (cart.isEmpty()) {
            QMessageBox::information(
                this,
                "Empty purchase",
                "Add at least one equipment item first.");
            return;
        }

        QDialog dialog(this);
        dialog.setWindowTitle("Review purchase");
        dialog.resize(800, 500);

        auto *layout = new QVBoxLayout(&dialog);

        auto *table = new QTableWidget;
        table->setColumnCount(5);

        table->setHorizontalHeaderLabels({
            "Equipment",
            "Quantity",
            "Unit price (MAD)",
            "Line total (MAD)",
            "Remove"
        });

        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->verticalHeader()->setVisible(false);
        table->horizontalHeader()->setSectionResizeMode(
            0, QHeaderView::Stretch);

        layout->addWidget(table);

        auto *totalLabel = new QLabel;
        totalLabel->setStyleSheet(
            "font-size:18px;font-weight:700;");

        layout->addWidget(totalLabel);

        // Declare the function first so it can call itself.
        std::function<void()> refreshCartTable;

        refreshCartTable = [this, table, totalLabel,
                            &dialog, &refreshCartTable]() {
            table->setRowCount(0);

            double total = 0;

            for (int i = 0; i < cart.size(); ++i) {
                const CartItem &item = cart[i];

                const int row = table->rowCount();
                table->insertRow(row);

                const double lineTotal =
                    item.quantity * item.unitPrice;

                total += lineTotal;

                table->setItem(
                    row, 0,
                    new QTableWidgetItem(item.name));

                table->setItem(
                    row, 1,
                    new QTableWidgetItem(
                        QString::number(item.quantity)));

                table->setItem(
                    row, 2,
                    new QTableWidgetItem(
                        QString::number(item.unitPrice, 'f', 2)));

                table->setItem(
                    row, 3,
                    new QTableWidgetItem(
                        QString::number(lineTotal, 'f', 2)));

                auto *remove = new QPushButton("Remove");
                remove->setObjectName("danger");

                QObject::connect(
                    remove,
                    &QPushButton::clicked,
                    &dialog,
                    [this, i, &refreshCartTable]() {
                        cart.removeAt(i);
                        refreshCartTable();
                    });

                table->setCellWidget(row, 4, remove);
            }

            totalLabel->setText(
                QString("Purchase total: MAD %1")
                    .arg(total, 0, 'f', 2));
        };

        refreshCartTable();

        auto *buttons = new QHBoxLayout;

        auto *close = new QPushButton("Back");
        close->setObjectName("secondary");

        auto *complete = new QPushButton("Complete Purchase");
        complete->setObjectName("primary");

        buttons->addWidget(close);
        buttons->addStretch();
        buttons->addWidget(complete);

        layout->addLayout(buttons);

        connect(close, &QPushButton::clicked,
                &dialog, &QDialog::reject);

        connect(complete, &QPushButton::clicked,
                &dialog, [&]() {
            if (cart.isEmpty()) {
                QMessageBox::warning(
                    &dialog,
                    "Empty purchase",
                    "There are no items to purchase.");
                return;
            }

            if (completePurchase()) {
                dialog.accept();
            }
        });

        dialog.exec();
    }

    bool completePurchase() {
        if (cart.isEmpty())
            return false;

        if (!db.transaction()) {
            QMessageBox::critical(
                this,
                "Database error",
                "Could not start the purchase transaction.");
            return false;
        }

        double purchaseTotal = 0;

        // Recheck stock and current prices inside the transaction.
        QVector<CartItem> finalItems = cart;

        for (CartItem &item : finalItems) {
            QSqlQuery find;

            find.prepare(
                "SELECT name,price,stock FROM equipment WHERE id=?");

            find.addBindValue(item.equipmentId);

            if (!find.exec() || !find.next()) {
                db.rollback();

                QMessageBox::critical(
                    this,
                    "Purchase failed",
                    "An equipment item could not be found.");

                return false;
            }

            const int stock = find.value(2).toInt();

            if (item.quantity > stock) {
                db.rollback();

                QMessageBox::warning(
                    this,
                    "Insufficient stock",
                    QString("%1 has only %2 unit(s) available.")
                        .arg(item.name)
                        .arg(stock));

                return false;
            }

            item.name = find.value(0).toString();
            item.unitPrice = find.value(1).toDouble();

            purchaseTotal += item.quantity * item.unitPrice;
        }

        const QString purchaseDate =
            QDateTime::currentDateTime().toString(Qt::ISODate);

        QSqlQuery purchase;

        purchase.prepare(
            "INSERT INTO purchases(total,purchased_at) VALUES(?,?)");

        purchase.addBindValue(purchaseTotal);
        purchase.addBindValue(purchaseDate);

        if (!purchase.exec()) {
            db.rollback();
            showDbError("Could not create purchase", purchase.lastError());
            return false;
        }

        const int purchaseId =
            purchase.lastInsertId().toInt();

        for (const CartItem &item : finalItems) {
            QSqlQuery update;

            update.prepare(
                "UPDATE equipment SET stock=stock-? "
                "WHERE id=? AND stock>=?");

            update.addBindValue(item.quantity);
            update.addBindValue(item.equipmentId);
            update.addBindValue(item.quantity);

            if (!update.exec() || update.numRowsAffected() != 1) {
                db.rollback();

                QMessageBox::warning(
                    this,
                    "Purchase failed",
                    "Stock could not be updated. "
                    "The purchase was cancelled.");

                return false;
            }

            QSqlQuery insert;

            insert.prepare(
                "INSERT INTO sales("
                "equipment_id,equipment_name,quantity,"
                "unit_price,total,sold_at,purchase_id"
                ") VALUES(?,?,?,?,?,?,?)");

            insert.addBindValue(item.equipmentId);
            insert.addBindValue(item.name);
            insert.addBindValue(item.quantity);
            insert.addBindValue(item.unitPrice);
            insert.addBindValue(item.quantity * item.unitPrice);
            insert.addBindValue(purchaseDate);
            insert.addBindValue(purchaseId);

            if (!insert.exec()) {
                db.rollback();
                showDbError("Could not save purchase item",
                            insert.lastError());
                return false;
            }
        }

        if (!db.commit()) {
            db.rollback();

            QMessageBox::critical(
                this,
                "Purchase failed",
                "Could not commit the purchase to the database.");

            return false;
        }

        cart.clear();

        QMessageBox::information(
            this,
            "Purchase completed",
            QString("Purchase #%1 completed successfully.\n"
                    "Total: MAD %2")
                .arg(purchaseId)
                .arg(purchaseTotal, 0, 'f', 2));

        refreshAll();

        return true;
    }

    void loadEquipment() {
        if (!equipmentTable)
            return;

        const QString filter =
            equipmentSearch->text().trimmed();

        QSqlQuery q;

        q.prepare(
            "SELECT id,name,category,price,stock,description "
            "FROM equipment "
            "WHERE CAST(id AS TEXT) LIKE ? "
            "OR name LIKE ? OR category LIKE ? "
            "ORDER BY id DESC");

        const QString like = "%" + filter + "%";

        q.addBindValue(like);
        q.addBindValue(like);
        q.addBindValue(like);

        if (!q.exec()) {
            showDbError("Could not load equipment", q.lastError());
            return;
        }

        equipmentTable->setSortingEnabled(false);
        equipmentTable->setRowCount(0);

        while (q.next()) {
            const int row = equipmentTable->rowCount();
            equipmentTable->insertRow(row);

            for (int col = 0; col < 6; ++col) {
                QString value = q.value(col).toString();

                if (col == 3) {
                    value = QString::number(
                        q.value(col).toDouble(), 'f', 2);
                }

                auto *item = new QTableWidgetItem(value);

                if (col == 0 || col == 3 || col == 4)
                    item->setTextAlignment(Qt::AlignCenter);

                equipmentTable->setItem(row, col, item);
            }
        }

        equipmentTable->setSortingEnabled(true);
    }

    void loadSales() {
        if (!salesTable)
            return;

        QSqlQuery q(
            "SELECT p.id,"
            "GROUP_CONCAT(s.equipment_name, ', '),"
            "COALESCE(SUM(s.quantity),0),"
            "p.total,p.purchased_at "
            "FROM purchases p "
            "LEFT JOIN sales s ON s.purchase_id=p.id "
            "GROUP BY p.id "
            "ORDER BY p.id DESC");

        if (!q.exec()) {
            showDbError("Could not load sales", q.lastError());
            return;
        }

        salesTable->setSortingEnabled(false);
        salesTable->setRowCount(0);

        while (q.next()) {
            const int row = salesTable->rowCount();
            salesTable->insertRow(row);

            for (int col = 0; col < 5; ++col) {
                QString value = q.value(col).toString();

                if (col == 3) {
                    value = QString::number(
                        q.value(col).toDouble(), 'f', 2);
                }

                if (col == 4) {
                    QDateTime dt =
                        QDateTime::fromString(value, Qt::ISODate);

                    if (dt.isValid())
                        value = dt.toString("yyyy-MM-dd HH:mm");
                }

                salesTable->setItem(
                    row, col,
                    new QTableWidgetItem(value));
            }
        }

        salesTable->setSortingEnabled(true);
    }

    void loadDashboardPurchases() {
        if (!purchaseHistoryTable)
            return;

        const int day = filterDay->currentData().toInt();
        const int month = filterMonth->currentData().toInt();
        const int year = filterYear->currentData().toInt();

        QString sql =
            "SELECT p.id,"
            "GROUP_CONCAT(s.equipment_name, ', '),"
            "COALESCE(SUM(s.quantity),0),"
            "p.total,p.purchased_at "
            "FROM purchases p "
            "LEFT JOIN sales s ON s.purchase_id=p.id ";

        QStringList conditions;

        if (year != 0)
            conditions << "strftime('%Y',p.purchased_at)=?";

        if (month != 0)
            conditions << "CAST(strftime('%m',p.purchased_at) AS INTEGER)=?";

        if (day != 0)
            conditions << "CAST(strftime('%d',p.purchased_at) AS INTEGER)=?";

        if (!conditions.isEmpty())
            sql += "WHERE " + conditions.join(" AND ") + " ";

        sql +=
            "GROUP BY p.id "
            "ORDER BY p.purchased_at DESC";

        QSqlQuery q;
        q.prepare(sql);

        if (year != 0)
            q.addBindValue(QString::number(year));

        if (month != 0)
            q.addBindValue(month);

        if (day != 0)
            q.addBindValue(day);

        if (!q.exec()) {
            showDbError(
                "Could not load purchase history",
                q.lastError());
            return;
        }

        purchaseHistoryTable->setSortingEnabled(false);
        purchaseHistoryTable->setRowCount(0);

        while (q.next()) {
            const int row = purchaseHistoryTable->rowCount();
            purchaseHistoryTable->insertRow(row);

            for (int col = 0; col < 5; ++col) {
                QString value = q.value(col).toString();

                if (col == 3) {
                    value = QString::number(
                        q.value(col).toDouble(), 'f', 2);
                }

                if (col == 4) {
                    QDateTime dt =
                        QDateTime::fromString(value, Qt::ISODate);

                    if (dt.isValid())
                        value = dt.toString("yyyy-MM-dd HH:mm");
                }

                purchaseHistoryTable->setItem(
                    row, col,
                    new QTableWidgetItem(value));
            }
        }

        purchaseHistoryTable->setSortingEnabled(true);
    }

    void refreshDashboard() {
        QSqlQuery q;

        q.exec(
            "SELECT COUNT(*),"
            "COALESCE(SUM(stock),0),"
            "COALESCE(SUM(price*stock),0) "
            "FROM equipment");

        if (q.next()) {
            equipmentCountLabel->setText(q.value(0).toString());
            stockCountLabel->setText(q.value(1).toString());

            inventoryValueLabel->setText(
                QString::number(q.value(2).toDouble(), 'f', 2));
        }

        q.exec(
            "SELECT COALESCE(SUM(total),0) FROM purchases");

        if (q.next()) {
            revenueLabel->setText(
                QString::number(q.value(0).toDouble(), 'f', 2));
        }
    }

    void refreshSaleChoices() {
        if (!saleEquipment)
            return;

        const int previous = saleEquipment->currentData().toInt();

        saleEquipment->clear();

        QSqlQuery q(
            "SELECT id,name,stock,price "
            "FROM equipment WHERE stock>0 ORDER BY name");

        while (q.next()) {
            const QString label =
                QString("%1  |  %2 in stock  |  MAD %3")
                    .arg(q.value(1).toString())
                    .arg(q.value(2).toInt())
                    .arg(q.value(3).toDouble(), 0, 'f', 2);

            saleEquipment->addItem(label, q.value(0));
        }

        const int index = saleEquipment->findData(previous);

        if (index >= 0)
            saleEquipment->setCurrentIndex(index);
    }

    void refreshAll() {
        refreshDashboard();
        loadEquipment();
        loadSales();
        loadDashboardPurchases();
        refreshSaleChoices();
    }

    void showDbError(const QString &title,
                     const QSqlError &error) {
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
