#include <QApplication>
#include <QMainWindow>
#include <QDialog>
#include <QMessageBox>
#include <QInputDialog>
#include <QFileDialog>
#include <QFile>
#include <QDir>
#include <QDateTime>
#include <QDate>
#include <QTimer>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QSqlRecord>
#include <QTableWidget>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QFrame>
#include <QStackedWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QTextEdit>
#include <QDateEdit>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include <QGroupBox>
#include <QTextDocument>
#include <QTextStream>
#include <QStatusBar>
#include <QCloseEvent>
#include <QRegularExpressionValidator>
#include <QAbstractSpinBox>
#include <QFileInfo>
#include <QMap>
#include <QSet>
#include <algorithm>
#include <functional>

static QString nowIso() {
    return QDateTime::currentDateTime().toString(Qt::ISODate);
}

static QString hashPassword(const QString &password, const QString &salt) {
    QByteArray digest = (salt + password).toUtf8();
    const QByteArray saltBytes = salt.toUtf8();

    for (int i = 0; i < 100000; ++i)
        digest = QCryptographicHash::hash(
            digest + saltBytes,
            QCryptographicHash::Sha256
        );

    return QString::fromLatin1(digest.toHex());
}

static QString newSalt() {
    QByteArray b(16, Qt::Uninitialized);

    for (int i = 0; i < b.size(); ++i)
        b[i] = char(QRandomGenerator::global()->bounded(256));

    return QString::fromLatin1(b.toHex());
}

static QDoubleSpinBox *moneyBox(double value = 0) {
    auto *s = new QDoubleSpinBox;
    s->setRange(0, 1000000000);
    s->setDecimals(2);
    s->setValue(value);
    s->setButtonSymbols(QAbstractSpinBox::NoButtons);
    return s;
}

static QSpinBox *quantityBox(int value = 0, int minimum = 0) {
    auto *s = new QSpinBox;
    s->setRange(minimum, 100000000);
    s->setValue(value);

    if (minimum == 0)
        s->setSpecialValueText("");

    s->setButtonSymbols(QAbstractSpinBox::NoButtons);
    return s;
}

class LoginDialog : public QDialog {
public:
    QString username;

    LoginDialog(QSqlDatabase &db, QWidget *parent = nullptr)
        : QDialog(parent), db_(db) {

        setWindowTitle("Equipment Manager — Sign in");
        setMinimumWidth(390);

        auto *v = new QVBoxLayout(this);
        auto *title = new QLabel("EQUIPMENT MANAGER");
        title->setStyleSheet("font-size:20px;font-weight:800;");
        v->addWidget(title);

        auto *form = new QFormLayout;
        user_ = new QLineEdit;
        pass_ = new QLineEdit;
        pass_->setEchoMode(QLineEdit::Password);

        form->addRow("Username", user_);
        form->addRow("Password", pass_);
        v->addLayout(form);

        auto *row = new QHBoxLayout;
        auto *login = new QPushButton("Log in");
        auto *create = new QPushButton("Create account");
        login->setDefault(true);

        row->addWidget(login);
        row->addWidget(create);
        v->addLayout(row);

        connect(login, &QPushButton::clicked,
                this, &LoginDialog::doLogin);

        connect(pass_, &QLineEdit::returnPressed,
                this, &LoginDialog::doLogin);

        connect(create, &QPushButton::clicked,
                this, &LoginDialog::createAccount);

        auto *hint = new QLabel(
            "New accounts require administrator credentials."
        );
        hint->setStyleSheet("color:#687589;");
        v->addWidget(hint);
    }

private:
    QSqlDatabase &db_;
    QLineEdit *user_, *pass_;

    void doLogin() {
        const QString u = user_->text().trimmed();

        if (u.isEmpty() || pass_->text().isEmpty()) {
            QMessageBox::warning(
                this,
                "Missing credentials",
                "Enter username and password."
            );
            return;
        }

        QSqlQuery q(db_);
        q.prepare(
            "SELECT password_hash,salt,role,active "
            "FROM app_users WHERE username=? COLLATE NOCASE"
        );
        q.addBindValue(u);

        if (!q.exec() || !q.next() ||
            q.value(3).toInt() != 1 ||
            hashPassword(pass_->text(), q.value(1).toString())
                != q.value(0).toString()) {

            QMessageBox::warning(
                this,
                "Login failed",
                "Invalid credentials or disabled account."
            );
            return;
        }

        username = u;
        accept();
    }

    void createAccount() {
        QDialog d(this);
        d.setWindowTitle(
            "Create account — administrator authorization"
        );

        auto *v = new QVBoxLayout(&d);
        auto *f = new QFormLayout;

        QLineEdit admin, adminPass, newUser, newPass, confirm;

        adminPass.setEchoMode(QLineEdit::Password);
        newPass.setEchoMode(QLineEdit::Password);
        confirm.setEchoMode(QLineEdit::Password);

        QComboBox role;
        role.addItem("User", "user");
        role.addItem("Admin", "admin");

        f->addRow("Administrator username", &admin);
        f->addRow("Administrator password", &adminPass);
        f->addRow("New username", &newUser);
        f->addRow("New password", &newPass);
        f->addRow("Confirm password", &confirm);
        f->addRow("Account type", &role);

        v->addLayout(f);

        auto *buttons = new QHBoxLayout;
        auto *ok = new QPushButton("Create");
        auto *cancel = new QPushButton("Cancel");

        buttons->addWidget(ok);
        buttons->addWidget(cancel);
        v->addLayout(buttons);

        connect(cancel, &QPushButton::clicked,
                &d, &QDialog::reject);

        connect(ok, &QPushButton::clicked, this, [&, this]() {
            QSqlQuery a(db_);

            a.prepare(
                "SELECT password_hash,salt,role,active "
                "FROM app_users WHERE username=? COLLATE NOCASE"
            );
            a.addBindValue(admin.text().trimmed());

            if (!a.exec() || !a.next() ||
                a.value(2).toString() != "admin" ||
                a.value(3).toInt() != 1 ||
                hashPassword(adminPass.text(), a.value(1).toString())
                    != a.value(0).toString()) {

                QMessageBox::warning(
                    &d,
                    "Authorization failed",
                    "Valid administrator credentials are required."
                );
                return;
            }

            if (newUser.text().trimmed().isEmpty() ||
                newPass.text().size() < 8) {

                QMessageBox::warning(
                    &d,
                    "Invalid account",
                    "Enter a username and a password of at least 8 characters."
                );
                return;
            }

            if (newPass.text() != confirm.text()) {
                QMessageBox::warning(
                    &d,
                    "Password mismatch",
                    "The passwords do not match."
                );
                return;
            }

            QString salt = newSalt();

            QSqlQuery ins(db_);
            ins.prepare(
                "INSERT INTO app_users("
                "username,password_hash,salt,role,active,created_at,created_by"
                ") VALUES(?,?,?,?,1,?,?)"
            );

            ins.addBindValue(newUser.text().trimmed());
            ins.addBindValue(hashPassword(newPass.text(), salt));
            ins.addBindValue(salt);
            ins.addBindValue(role.currentData().toString());
            ins.addBindValue(nowIso());
            ins.addBindValue(admin.text().trimmed());

            if (!ins.exec()) {
                QMessageBox::warning(
                    &d,
                    "Could not create account",
                    ins.lastError().text()
                );
                return;
            }

            QMessageBox::information(
                &d,
                "Account created",
                "The new account has been created."
            );

            d.accept();
        });

        d.exec();
    }
};

class EquipmentDialog : public QDialog {
public:
    QComboBox *name, *category;
    QLineEdit *description;
    QDoubleSpinBox *buy, *sell;
    QSpinBox *qty, *threshold;
    int matchedId = -1;
    bool editMode = false;

    EquipmentDialog(
        QSqlDatabase &db,
        QWidget *parent = nullptr,
        int id = -1
    ) : QDialog(parent), db_(db) {

        editMode = id > 0;

        setWindowTitle(
            editMode ? "Edit equipment" : "Add equipment / stock"
        );
        setMinimumWidth(460);

        auto *v = new QVBoxLayout(this);
        auto *f = new QFormLayout;

        name = new QComboBox;
        name->setEditable(true);
        name->setInsertPolicy(QComboBox::NoInsert);

        category = new QComboBox;
        category->setEditable(true);
        category->setInsertPolicy(QComboBox::NoInsert);

        description = new QLineEdit;
        buy = moneyBox();
        sell = moneyBox();
        qty = quantityBox(0);
        threshold = quantityBox(5);

        QSqlQuery q(db_);

        q.exec("SELECT DISTINCT name FROM equipment ORDER BY name");
        while (q.next())
            name->addItem(q.value(0).toString());

        q.exec("SELECT DISTINCT category FROM equipment ORDER BY category");
        while (q.next())
            category->addItem(q.value(0).toString());

        f->addRow("Equipment name", name);
        f->addRow("Category", category);
        f->addRow("Description / variant", description);
        f->addRow("Buying price (MAD)", buy);
        f->addRow("Selling price (MAD)", sell);
        f->addRow(editMode ? "Current stock" : "Quantity to add", qty);
        f->addRow("Low-stock threshold", threshold);

        v->addLayout(f);

        connect(name, &QComboBox::currentTextChanged,
                this, [this](const QString &n) {
            if (editMode)
                return;

            loadMatchingName(n);
        });

        auto *buttons = new QHBoxLayout;
        auto *save = new QPushButton("Save");
        auto *cancel = new QPushButton("Cancel");

        buttons->addWidget(save);
        buttons->addWidget(cancel);
        v->addLayout(buttons);

        connect(cancel, &QPushButton::clicked,
                this, &QDialog::reject);

        connect(save, &QPushButton::clicked, this, [this]() {
            if (name->currentText().trimmed().isEmpty() ||
                category->currentText().trimmed().isEmpty()) {

                QMessageBox::warning(
                    this,
                    "Required fields",
                    "Name and category are required."
                );
                return;
            }

            if (!editMode && qty->value() < 0)
                return;

            accept();
        });

        if (editMode) {
            QSqlQuery e(db_);
            e.prepare(
                "SELECT name,category,description,buy_price,sell_price,"
                "stock,low_stock FROM equipment WHERE id=?"
            );
            e.addBindValue(id);

            if (e.exec() && e.next()) {
                matchedId = id;
                name->setCurrentText(e.value(0).toString());
                category->setCurrentText(e.value(1).toString());
                description->setText(e.value(2).toString());
                buy->setValue(e.value(3).toDouble());
                sell->setValue(e.value(4).toDouble());
                qty->setValue(e.value(5).toInt());
                threshold->setValue(e.value(6).toInt());
            }

            qty->setEnabled(false);
        }
    }

private:
    QSqlDatabase &db_;

    void loadMatchingName(const QString &n) {
        QSqlQuery q(db_);

        q.prepare(
            "SELECT id,category,description,buy_price,sell_price,low_stock "
            "FROM equipment WHERE name=? COLLATE NOCASE "
            "ORDER BY id DESC LIMIT 1"
        );

        q.addBindValue(n.trimmed());

        if (q.exec() && q.next()) {
            matchedId = q.value(0).toInt();
            category->setCurrentText(q.value(1).toString());
            description->setText(q.value(2).toString());
            buy->setValue(q.value(3).toDouble());
            sell->setValue(q.value(4).toDouble());
            threshold->setValue(q.value(5).toInt());
            qty->clear();
        } else {
            matchedId = -1;
        }
    }
};

class MainWindow : public QMainWindow {
    QSqlDatabase db;
    QString currentUser, currentRole;

    QStackedWidget *pages = nullptr;
    QTableWidget *equipmentTable = nullptr;
    QTableWidget *historyTable = nullptr;
    QTableWidget *usersTable = nullptr;

    QLineEdit *equipmentSearch = nullptr;

    QComboBox *saleEquipment = nullptr;
    QComboBox *historyCategory = nullptr;
    QComboBox *historyName = nullptr;

    QSpinBox *saleQty = nullptr;
    QDoubleSpinBox *salePrice = nullptr;

    QComboBox *filterDay = nullptr;
    QComboBox *filterMonth = nullptr;
    QComboBox *filterYear = nullptr;

    QLabel *mTypes = nullptr;
    QLabel *mStock = nullptr;
    QLabel *mValue = nullptr;
    QLabel *mRevenue = nullptr;
    QLabel *mProfit = nullptr;
    QLabel *mLow = nullptr;

public:
    MainWindow() {
        setWindowTitle("Equipment Management & Sales");
        resize(1250, 800);
        setMinimumSize(980, 650);

        if (!initDb()) {
            QMessageBox::critical(
                this,
                "Database error",
                db.lastError().text()
            );
            QTimer::singleShot(0, qApp, &QCoreApplication::quit);
            return;
        }

        LoginDialog login(db);

        if (login.exec() != QDialog::Accepted) {
            QTimer::singleShot(0, qApp, &QCoreApplication::quit);
            return;
        }

        currentUser = login.username;

        QSqlQuery r(db);
        r.prepare(
            "SELECT role FROM app_users WHERE username=? COLLATE NOCASE"
        );
        r.addBindValue(currentUser);
        r.exec();

        if (r.next())
            currentRole = r.value(0).toString();

        audit("LOGIN", "User logged in");

        buildUi();
        refreshAll();

        statusBar()->showMessage("Signed in as " + currentUser);
    }

protected:
    void closeEvent(QCloseEvent *e) override {
        if (!db.isOpen()) {
            e->accept();
            return;
        }

        backupOnClose();
        e->accept();
    }

private:
    bool initDb() {
        QString dir =
            QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

        if (!QDir().mkpath(dir))
            return false;

        db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName(dir + "/equipment_manager.sqlite");

        if (!db.open())
            return false;

        QSqlQuery q(db);
        q.exec("PRAGMA foreign_keys=ON");

        const QStringList ddl = {
            "CREATE TABLE IF NOT EXISTS equipment("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "name TEXT NOT NULL,"
            "category TEXT NOT NULL,"
            "description TEXT,"
            "buy_price REAL NOT NULL DEFAULT 0,"
            "sell_price REAL NOT NULL DEFAULT 0,"
            "price REAL NOT NULL DEFAULT 0,"
            "stock INTEGER NOT NULL DEFAULT 0,"
            "low_stock INTEGER NOT NULL DEFAULT 5,"
            "created_at TEXT NOT NULL)",

            "CREATE TABLE IF NOT EXISTS purchases("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "total REAL NOT NULL DEFAULT 0,"
            "purchased_at TEXT NOT NULL,"
            "user TEXT)",

            "CREATE TABLE IF NOT EXISTS sales("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "equipment_id INTEGER NOT NULL,"
            "equipment_name TEXT NOT NULL,"
            "quantity INTEGER NOT NULL CHECK(quantity>0),"
            "unit_price REAL NOT NULL,"
            "total REAL NOT NULL,"
            "sold_at TEXT NOT NULL,"
            "purchase_id INTEGER,"
            "unit_cost REAL NOT NULL DEFAULT 0,"
            "user TEXT,"
            "returned_qty INTEGER NOT NULL DEFAULT 0,"
            "FOREIGN KEY(equipment_id) REFERENCES equipment(id))",

            "CREATE TABLE IF NOT EXISTS stock_movements("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "equipment_id INTEGER,"
            "equipment_name TEXT NOT NULL,"
            "movement_type TEXT NOT NULL,"
            "quantity INTEGER NOT NULL,"
            "buy_price REAL NOT NULL DEFAULT 0,"
            "sell_price REAL NOT NULL DEFAULT 0,"
            "reference_id INTEGER,"
            "notes TEXT,"
            "user TEXT,"
            "created_at TEXT NOT NULL)",

            "CREATE TABLE IF NOT EXISTS app_users("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "username TEXT NOT NULL UNIQUE COLLATE NOCASE,"
            "password_hash TEXT NOT NULL,"
            "salt TEXT NOT NULL,"
            "role TEXT NOT NULL CHECK(role IN('admin','user')),"
            "active INTEGER NOT NULL DEFAULT 1,"
            "created_at TEXT NOT NULL,"
            "created_by TEXT)",

            "CREATE TABLE IF NOT EXISTS activity_log("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "username TEXT,"
            "action TEXT,"
            "details TEXT,"
            "created_at TEXT NOT NULL)",

            "CREATE TABLE IF NOT EXISTS returns("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "sale_id INTEGER NOT NULL,"
            "quantity INTEGER NOT NULL,"
            "amount REAL NOT NULL,"
            "created_at TEXT NOT NULL,"
            "user TEXT)"
        };

        for (const QString &s : ddl) {
            if (!q.exec(s))
                return false;
        }

        // Migrate the original schema without discarding existing records.
        QSet<QString> cols;

        q.exec("PRAGMA table_info(equipment)");
        while (q.next())
            cols.insert(q.value(1).toString());

        auto addCol = [&](const QString &n, const QString &sql) {
            if (!cols.contains(n) && !q.exec(sql))
                return false;

            return true;
        };

        if (!addCol(
                "buy_price",
                "ALTER TABLE equipment ADD COLUMN "
                "buy_price REAL NOT NULL DEFAULT 0"))
            return false;

        if (!addCol(
                "sell_price",
                "ALTER TABLE equipment ADD COLUMN "
                "sell_price REAL NOT NULL DEFAULT 0"))
            return false;

        if (!addCol(
                "low_stock",
                "ALTER TABLE equipment ADD COLUMN "
                "low_stock INTEGER NOT NULL DEFAULT 5"))
            return false;

        q.exec(
            "UPDATE equipment SET sell_price=price "
            "WHERE sell_price=0 AND price>0"
        );

        QSet<QString> pc;

        q.exec("PRAGMA table_info(purchases)");
        while (q.next())
            pc.insert(q.value(1).toString());

        if (!pc.contains("user") &&
            !q.exec("ALTER TABLE purchases ADD COLUMN user TEXT"))
            return false;

        QSet<QString> sc;

        q.exec("PRAGMA table_info(sales)");
        while (q.next())
            sc.insert(q.value(1).toString());

        if (!sc.contains("unit_cost") &&
            !q.exec(
                "ALTER TABLE sales ADD COLUMN "
                "unit_cost REAL NOT NULL DEFAULT 0"))
            return false;

        if (!sc.contains("user") &&
            !q.exec("ALTER TABLE sales ADD COLUMN user TEXT"))
            return false;

        if (!sc.contains("returned_qty") &&
            !q.exec(
                "ALTER TABLE sales ADD COLUMN "
                "returned_qty INTEGER NOT NULL DEFAULT 0"))
            return false;

        if (!sc.contains("purchase_id") &&
            !q.exec(
                "ALTER TABLE sales ADD COLUMN purchase_id INTEGER"))
            return false;

        if (!sc.contains("purchase_id")) {
            q.exec(
                "INSERT INTO purchases(total,purchased_at,user) "
                "SELECT COALESCE(SUM(total),0),MIN(sold_at),'' FROM sales"
            );

            q.exec(
                "UPDATE sales SET purchase_id="
                "(SELECT MAX(id) FROM purchases) "
                "WHERE purchase_id IS NULL"
            );
        }

        QSqlQuery count(db);
        count.exec("SELECT COUNT(*) FROM app_users");
        count.next();

        if (count.value(0).toInt() == 0) {
            QString salt = newSalt();

            QSqlQuery ins(db);
            ins.prepare(
                "INSERT INTO app_users("
                "username,password_hash,salt,role,active,created_at,created_by"
                ") VALUES('yassine',?,?,'admin',1,?,'SYSTEM')"
            );

            ins.addBindValue(hashPassword("197382645", salt));
            ins.addBindValue(salt);
            ins.addBindValue(nowIso());

            if (!ins.exec())
                return false;
        }

        return true;
    }

    bool admin() const {
        return currentRole == "admin";
    }

    void audit(const QString &action, const QString &details) {
        QSqlQuery q(db);

        q.prepare(
            "INSERT INTO activity_log(username,action,details,created_at) "
            "VALUES(?,?,?,?)"
        );

        q.addBindValue(currentUser);
        q.addBindValue(action);
        q.addBindValue(details);
        q.addBindValue(nowIso());

        q.exec();
    }

    QPushButton *button(
        const QString &t,
        const QString &color = "primary"
    ) {
        auto *b = new QPushButton(t);
        b->setObjectName(color);
        return b;
    }

    QWidget *title(const QString &t, const QString &s) {
        auto *w = new QWidget;
        auto *l = new QVBoxLayout(w);

        l->setContentsMargins(0, 0, 0, 8);

        auto *a = new QLabel(t);
        a->setStyleSheet(
            "font-size:25px;font-weight:750;color:#142238;"
        );

        auto *b = new QLabel(s);
        b->setStyleSheet("color:#718096;");

        l->addWidget(a);
        l->addWidget(b);

        return w;
    }

    QFrame *metric(const QString &t, QLabel **out) {
        auto *f = new QFrame;

        f->setStyleSheet(
            "background:white;"
            "border:1px solid #e5eaf1;"
            "border-radius:10px;"
        );

        auto *l = new QVBoxLayout(f);
        auto *a = new QLabel(t);

        *out = new QLabel("0");
        (*out)->setStyleSheet(
            "font-size:25px;font-weight:750;"
        );

        l->addWidget(a);
        l->addWidget(*out);

        return f;
    }

    void buildUi() {
        auto *c = new QWidget;
        auto *root = new QHBoxLayout(c);

        root->setContentsMargins(0, 0, 0, 0);

        auto *side = new QWidget;
        side->setFixedWidth(210);
        side->setStyleSheet("background:#142238;");

        auto *sl = new QVBoxLayout(side);
        auto *brand = new QLabel("EQUIPMANAGER");

        brand->setStyleSheet(
            "color:white;font-size:19px;font-weight:800;padding:16px;"
        );

        sl->addWidget(brand);

        pages = new QStackedWidget;

        auto addNav = [&](QString text, int i) {
            auto *b = new QPushButton(text);

            b->setStyleSheet(
                "color:white;text-align:left;padding:12px;border:0;"
            );

            sl->addWidget(b);

            connect(b, &QPushButton::clicked, this, [this, i]() {
                pages->setCurrentIndex(i);
                refreshAll();
            });
        };

        addNav("Dashboard", 0);
        addNav("Equipment", 1);
        addNav("Sales history", 2);

        if (admin())
            addNav("User management", 3);

        auto *pw = new QPushButton("Change my password");

        pw->setStyleSheet(
            "color:white;text-align:left;padding:12px;border:0;"
        );

        sl->addWidget(pw);

        connect(pw, &QPushButton::clicked,
                this, &MainWindow::changeOwnPassword);

        sl->addStretch();

        auto *who = new QLabel(currentUser + "  •  " + currentRole);
        who->setStyleSheet("color:#b8c6d9;padding:12px;");

        sl->addWidget(who);

        pages->addWidget(dashboardPage());
        pages->addWidget(equipmentPage());
        pages->addWidget(historyPage());

        if (admin())
            pages->addWidget(usersPage());

        root->addWidget(side);
        root->addWidget(pages, 1);

        setCentralWidget(c);

        setStyleSheet(
            "QMainWindow{background:#f3f6fb;}"
            "QWidget{font-family:'Segoe UI',Arial;font-size:13px;color:#172033;}"
            "QLineEdit,QComboBox,QSpinBox,QDoubleSpinBox,QDateEdit{"
            "background:white;border:1px solid #d7dfeb;"
            "border-radius:6px;padding:7px;}"
            "QTableWidget{background:white;border:1px solid #e5eaf1;"
            "gridline-color:#edf1f6;selection-background-color:#dbeafe;}"
            "QHeaderView::section{background:#f7f9fc;padding:9px;"
            "border:0;font-weight:650;}"
            "QPushButton#primary{background:#2563eb;color:white;border:0;"
            "border-radius:6px;padding:9px 14px;font-weight:650;}"
            "QPushButton#green{background:#15803d;color:white;border:0;"
            "border-radius:6px;padding:9px 14px;font-weight:650;}"
            "QPushButton#secondary{background:white;"
            "border:1px solid #d7dfeb;border-radius:6px;padding:8px 12px;}"
            "QPushButton#danger{background:#fff1f2;color:#be123c;"
            "border:1px solid #fecdd3;border-radius:6px;padding:8px 12px;}"
        );
    }

    QWidget *dashboardPage() {
        auto *p = new QWidget;
        auto *l = new QVBoxLayout(p);

        l->setContentsMargins(26, 24, 26, 24);

        l->addWidget(title(
            "Dashboard",
            "Inventory, revenue and profitability overview"
        ));

        auto *g = new QGridLayout;

        g->addWidget(metric("Equipment variants", &mTypes), 0, 0);
        g->addWidget(metric("Units in stock", &mStock), 0, 1);
        g->addWidget(
            metric("Inventory value at cost (MAD)", &mValue),
            0, 2
        );

        g->addWidget(metric("Sales revenue (MAD)", &mRevenue), 1, 0);
        g->addWidget(metric("Gross profit (MAD)", &mProfit), 1, 1);
        g->addWidget(metric("Low-stock items", &mLow), 1, 2);

        l->addLayout(g);

        auto *row = new QHBoxLayout;

        auto *b = button("Backup database", "secondary");
        auto *r = button("Restore backup", "secondary");

        row->addWidget(b);
        row->addWidget(r);
        row->addStretch();

        l->addLayout(row);

        connect(b, &QPushButton::clicked,
                this, &MainWindow::backupManual);

        connect(r, &QPushButton::clicked,
                this, &MainWindow::restoreBackup);

        l->addStretch();

        return p;
    }

    QWidget *equipmentPage() {
        auto *p = new QWidget;
        auto *l = new QVBoxLayout(p);

        l->setContentsMargins(26, 24, 26, 24);

        l->addWidget(title(
            "Equipment",
            "Manage catalogue, buying cost, selling price and stock"
        ));

        auto *bar = new QHBoxLayout;

        equipmentSearch = new QLineEdit;
        equipmentSearch->setPlaceholderText("Search equipment...");

        connect(
            equipmentSearch,
            &QLineEdit::textChanged,
            this,
            &MainWindow::loadEquipment
        );

        auto *a = button("+ Add equipment");
        auto *s = button("+ Add Sale", "green");
        auto *e = button("Edit", "secondary");
        auto *adj = button("Adjust stock", "secondary");
        auto *mov = button("Stock history", "secondary");
        auto *d = button("Delete", "danger");

        bar->addWidget(equipmentSearch, 1);
        bar->addWidget(a);
        bar->addWidget(s);
        bar->addWidget(e);
        bar->addWidget(adj);
        bar->addWidget(mov);
        bar->addWidget(d);

        l->addLayout(bar);

        equipmentTable = new QTableWidget;
        equipmentTable->setColumnCount(8);

        equipmentTable->setHorizontalHeaderLabels({
            "ID",
            "Name",
            "Category",
            "Description / variant",
            "Buying price",
            "Selling price",
            "Stock",
            "Low-stock at"
        });

        setupTable(equipmentTable);

        equipmentTable->horizontalHeader()->setSectionResizeMode(
            3, QHeaderView::Stretch
        );

        l->addWidget(equipmentTable, 1);

        connect(a, &QPushButton::clicked,
                this, &MainWindow::addEquipment);

        connect(s, &QPushButton::clicked,
                this, &MainWindow::addSale);

        connect(e, &QPushButton::clicked,
                this, &MainWindow::editEquipment);

        connect(adj, &QPushButton::clicked,
                this, &MainWindow::adjustStock);

        connect(mov, &QPushButton::clicked,
                this, &MainWindow::viewStockMovements);

        connect(d, &QPushButton::clicked,
                this, &MainWindow::deleteEquipment);

        return p;
    }

    QWidget *historyPage() {
        auto *p = new QWidget;
        auto *l = new QVBoxLayout(p);

        l->setContentsMargins(26, 24, 26, 24);

        l->addWidget(title(
            "Sales history",
            "Filter, inspect, return or export recorded sales"
        ));

        auto *f = new QHBoxLayout;

        filterDay = new QComboBox;
        filterDay->addItem("All days", "");

        for (int d = 1; d <= 31; ++d) {
            filterDay->addItem(
                QString::number(d),
                QString("%1").arg(d, 2, 10, QChar('0'))
            );
        }

        filterMonth = new QComboBox;
        filterMonth->addItem("All months", "");

        for (int m = 1; m <= 12; ++m) {
            filterMonth->addItem(
                QDate(2000, m, 1).toString("MMMM"),
                QString("%1").arg(m, 2, 10, QChar('0'))
            );
        }

        filterYear = new QComboBox;
        filterYear->addItem("All years", "");

        QSqlQuery years(db);
        years.exec(
            "SELECT DISTINCT strftime('%Y',sold_at) "
            "FROM sales ORDER BY 1 DESC"
        );

        QSet<QString> yearSet;

        while (years.next())
            yearSet.insert(years.value(0).toString());

        yearSet.insert(QString::number(QDate::currentDate().year()));

        QStringList yearList = yearSet.values();

        std::sort(
            yearList.begin(),
            yearList.end(),
            std::greater<QString>()
        );

        for (const QString &y : yearList)
            filterYear->addItem(y, y);

        filterYear->setCurrentIndex(
            filterYear->findData(
                QString::number(QDate::currentDate().year())
            )
        );

        filterMonth->setCurrentIndex(
            filterMonth->findData(
                QString("%1").arg(
                    QDate::currentDate().month(),
                    2,
                    10,
                    QChar('0')
                )
            )
        );

        historyCategory = new QComboBox;
        historyCategory->addItem("All categories", "");

        historyName = new QComboBox;
        historyName->addItem("All equipment", "");

        auto *apply = button("Apply filters");
        auto *exportBtn = button("Download Word report", "green");
        auto *ret = button("Return selected items", "secondary");
        auto *cancel = button("Cancel sale", "danger");

        f->addWidget(new QLabel("Day"));
        f->addWidget(filterDay);
        f->addWidget(new QLabel("Month"));
        f->addWidget(filterMonth);
        f->addWidget(new QLabel("Year"));
        f->addWidget(filterYear);
        f->addWidget(historyCategory, 1);
        f->addWidget(historyName, 1);
        f->addWidget(apply);
        f->addWidget(exportBtn);

        l->addLayout(f);

        historyTable = new QTableWidget;
        historyTable->setColumnCount(9);

        historyTable->setHorizontalHeaderLabels({
            "Sale ID",
            "Equipment",
            "Category",
            "Quantity",
            "Returned",
            "Unit price",
            "Revenue",
            "Gross profit",
            "Date"
        });

        setupTable(historyTable);

        historyTable->horizontalHeader()->setSectionResizeMode(
            1, QHeaderView::Stretch
        );

        l->addWidget(historyTable, 1);

        auto *actions = new QHBoxLayout;

        actions->addWidget(ret);
        actions->addWidget(cancel);
        actions->addStretch();

        l->addLayout(actions);

        connect(apply, &QPushButton::clicked,
                this, &MainWindow::loadHistory);

        connect(exportBtn, &QPushButton::clicked,
                this, &MainWindow::exportHistory);

        connect(ret, &QPushButton::clicked,
                this, &MainWindow::returnSale);

        connect(cancel, &QPushButton::clicked,
                this, &MainWindow::cancelSale);

        connect(
            historyCategory,
            &QComboBox::currentIndexChanged,
            this,
            [this]() {
                populateHistoryNames();
            }
        );

        return p;
    }

    QWidget *usersPage() {
        auto *p = new QWidget;
        auto *l = new QVBoxLayout(p);

        l->setContentsMargins(26, 24, 26, 24);

        l->addWidget(title(
            "User management",
            "Administrator-only account controls"
        ));

        auto *bar = new QHBoxLayout;

        auto *edit = button("Reset password", "secondary");
        auto *toggle = button("Enable / disable", "secondary");
        auto *del = button("Delete account", "danger");

        bar->addWidget(edit);
        bar->addWidget(toggle);
        bar->addWidget(del);
        bar->addStretch();

        l->addLayout(bar);

        usersTable = new QTableWidget;
        usersTable->setColumnCount(5);

        usersTable->setHorizontalHeaderLabels({
            "ID",
            "Username",
            "Role",
            "Active",
            "Created"
        });

        setupTable(usersTable);
        l->addWidget(usersTable, 1);

        connect(edit, &QPushButton::clicked,
                this, &MainWindow::resetUserPassword);

        connect(toggle, &QPushButton::clicked,
                this, &MainWindow::toggleUser);

        connect(del, &QPushButton::clicked,
                this, &MainWindow::deleteUser);

        return p;
    }

    void setupTable(QTableWidget *t) {
        t->setEditTriggers(QAbstractItemView::NoEditTriggers);
        t->setSelectionBehavior(QAbstractItemView::SelectRows);
        t->setSelectionMode(QAbstractItemView::SingleSelection);
        t->verticalHeader()->hide();
        t->setAlternatingRowColors(true);
        t->setSortingEnabled(true);
    }

    int selectedId(QTableWidget *t) const {
        return t && t->currentRow() >= 0 && t->item(t->currentRow(), 0)
            ? t->item(t->currentRow(), 0)->text().toInt()
            : -1;
    }

    void addMovement(
        int id,
        const QString &name,
        const QString &type,
        int qty,
        double buy,
        double sell,
        int ref,
        const QString &note
    ) {
        QSqlQuery q(db);

        q.prepare(
            "INSERT INTO stock_movements("
            "equipment_id,equipment_name,movement_type,quantity,"
            "buy_price,sell_price,reference_id,notes,user,created_at"
            ") VALUES(?,?,?,?,?,?,?,?,?,?)"
        );

        q.addBindValue(id);
        q.addBindValue(name);
        q.addBindValue(type);
        q.addBindValue(qty);
        q.addBindValue(buy);
        q.addBindValue(sell);
        q.addBindValue(ref);
        q.addBindValue(note);
        q.addBindValue(currentUser);
        q.addBindValue(nowIso());

        q.exec();
    }

    void addEquipment() {
        EquipmentDialog d(db, this);

        if (d.exec() != QDialog::Accepted)
            return;

        QString n = d.name->currentText().trimmed();
        QString c = d.category->currentText().trimmed();
        QString desc = d.description->text().trimmed();

        QSqlQuery q(db);
        int id = -1;

        QSqlQuery find(db);

        find.prepare(
            "SELECT id FROM equipment "
            "WHERE name=? COLLATE NOCASE "
            "AND category=? COLLATE NOCASE "
            "AND COALESCE(description,'')=? COLLATE NOCASE "
            "ORDER BY id DESC LIMIT 1"
        );

        find.addBindValue(n);
        find.addBindValue(c);
        find.addBindValue(desc);
        find.exec();

        if (find.next())
            id = find.value(0).toInt();

        if (id > 0) {
            QSqlQuery old(db);

            old.prepare(
                "SELECT stock,buy_price FROM equipment WHERE id=?"
            );

            old.addBindValue(id);
            old.exec();
            old.next();

            int oldStock = old.value(0).toInt();
            double oldCost = old.value(1).toDouble();
            int added = d.qty->value();

            double averageCost =
                oldCost <= 0
                    ? d.buy->value()
                    : ((oldStock + added) > 0
                        ? ((oldStock * oldCost) +
                           (added * d.buy->value())) /
                              (oldStock + added)
                        : d.buy->value());

            q.prepare(
                "UPDATE equipment SET "
                "stock=stock+?,buy_price=?,sell_price=?,price=?,"
                "low_stock=? WHERE id=?"
            );

            q.addBindValue(added);
            q.addBindValue(averageCost);
            q.addBindValue(d.sell->value());
            q.addBindValue(d.sell->value());
            q.addBindValue(d.threshold->value());
            q.addBindValue(id);
        } else {
            q.prepare(
                "INSERT INTO equipment("
                "name,category,description,buy_price,sell_price,"
                "price,stock,low_stock,created_at"
                ") VALUES(?,?,?,?,?,?,?,?,?)"
            );

            q.addBindValue(n);
            q.addBindValue(c);
            q.addBindValue(desc);
            q.addBindValue(d.buy->value());
            q.addBindValue(d.sell->value());
            q.addBindValue(d.sell->value());
            q.addBindValue(d.qty->value());
            q.addBindValue(d.threshold->value());
            q.addBindValue(nowIso());
        }

        if (!q.exec()) {
            error("Could not save equipment", q.lastError());
            return;
        }

        if (id < 0)
            id = q.lastInsertId().toInt();

        QSqlQuery purchase(db);

        purchase.prepare(
            "INSERT INTO purchases(total,purchased_at,user) "
            "VALUES(?,?,?)"
        );

        purchase.addBindValue(d.buy->value() * d.qty->value());
        purchase.addBindValue(nowIso());
        purchase.addBindValue(currentUser);
        purchase.exec();

        int purchaseId = purchase.lastInsertId().toInt();

        addMovement(
            id,
            n,
            "PURCHASE",
            d.qty->value(),
            d.buy->value(),
            d.sell->value(),
            purchaseId,
            "Stock received"
        );

        audit(
            "EQUIPMENT_ADD",
            n + " quantity " + QString::number(d.qty->value())
        );

        refreshAll();
    }

    void editEquipment() {
        int id = selectedId(equipmentTable);

        if (id < 0) {
            QMessageBox::information(
                this,
                "Select equipment",
                "Select an item first."
            );
            return;
        }

        EquipmentDialog d(db, this, id);

        if (d.exec() != QDialog::Accepted)
            return;

        QSqlQuery q(db);

        q.prepare(
            "UPDATE equipment SET "
            "name=?,category=?,description=?,buy_price=?,"
            "sell_price=?,price=?,low_stock=? WHERE id=?"
        );

        q.addBindValue(d.name->currentText().trimmed());
        q.addBindValue(d.category->currentText().trimmed());
        q.addBindValue(d.description->text().trimmed());
        q.addBindValue(d.buy->value());
        q.addBindValue(d.sell->value());
        q.addBindValue(d.sell->value());
        q.addBindValue(d.threshold->value());
        q.addBindValue(id);

        if (!q.exec()) {
            error("Could not update equipment", q.lastError());
            return;
        }

        audit(
            "EQUIPMENT_EDIT",
            "Equipment ID " + QString::number(id)
        );

        refreshAll();
    }

    void adjustStock() {
        int id = selectedId(equipmentTable);

        if (id < 0) {
            QMessageBox::information(
                this,
                "Select equipment",
                "Select an item first."
            );
            return;
        }

        QSqlQuery q(db);

        q.prepare(
            "SELECT name,stock,buy_price,sell_price "
            "FROM equipment WHERE id=?"
        );

        q.addBindValue(id);
        q.exec();

        if (!q.next())
            return;

        QString name = q.value(0).toString();
        int current = q.value(1).toInt();

        bool ok = false;

        int delta = QInputDialog::getInt(
            this,
            "Adjust stock",
            "Enter the stock change (negative to remove units):",
            0,
            -current,
            100000000,
            1,
            &ok
        );

        if (!ok || delta == 0)
            return;

        QString reason = QInputDialog::getText(
            this,
            "Adjustment reason",
            "Reason for this stock correction:",
            QLineEdit::Normal,
            "Manual correction",
            &ok
        );

        if (!ok || reason.trimmed().isEmpty())
            return;

        QSqlQuery u(db);

        u.prepare(
            "UPDATE equipment SET stock=stock+? "
            "WHERE id=? AND stock+?>=0"
        );

        u.addBindValue(delta);
        u.addBindValue(id);
        u.addBindValue(delta);

        if (!u.exec() || u.numRowsAffected() != 1) {
            error("Stock adjustment failed", u.lastError());
            return;
        }

        addMovement(
            id,
            name,
            "ADJUSTMENT",
            delta,
            q.value(2).toDouble(),
            q.value(3).toDouble(),
            0,
            reason
        );

        audit(
            "STOCK_ADJUST",
            name + " delta " + QString::number(delta) + ": " + reason
        );

        refreshAll();
    }

    void viewStockMovements() {
        QDialog d(this);

        d.setWindowTitle("Stock movement history");
        d.resize(950, 520);

        auto *l = new QVBoxLayout(&d);
        auto *t = new QTableWidget;

        t->setColumnCount(8);

        t->setHorizontalHeaderLabels({
            "Date",
            "Equipment",
            "Movement",
            "Quantity",
            "Buying price",
            "Selling price",
            "User",
            "Notes"
        });

        setupTable(t);

        t->horizontalHeader()->setSectionResizeMode(
            1, QHeaderView::Stretch
        );

        t->horizontalHeader()->setSectionResizeMode(
            7, QHeaderView::Stretch
        );

        QSqlQuery q(db);

        q.exec(
            "SELECT created_at,equipment_name,movement_type,quantity,"
            "buy_price,sell_price,user,notes "
            "FROM stock_movements ORDER BY id DESC"
        );

        while (q.next()) {
            int r = t->rowCount();
            t->insertRow(r);

            for (int c = 0; c < 8; ++c) {
                QString v = q.value(c).toString();

                if (c == 4 || c == 5)
                    v = QString::number(q.value(c).toDouble(), 'f', 2);

                if (c == 0) {
                    QDateTime dt = QDateTime::fromString(v, Qt::ISODate);

                    if (dt.isValid())
                        v = dt.toString("yyyy-MM-dd HH:mm");
                }

                t->setItem(r, c, new QTableWidgetItem(v));
            }
        }

        l->addWidget(t);

        auto *close = new QPushButton("Close");
        l->addWidget(close);

        connect(close, &QPushButton::clicked,
                &d, &QDialog::accept);

        d.exec();
    }

    void changeOwnPassword() {
        bool ok = false;

        QString old = QInputDialog::getText(
            this,
            "Change password",
            "Current password:",
            QLineEdit::Password,
            {},
            &ok
        );

        if (!ok)
            return;

        QSqlQuery q(db);

        q.prepare(
            "SELECT password_hash,salt FROM app_users "
            "WHERE username=? COLLATE NOCASE"
        );

        q.addBindValue(currentUser);
        q.exec();

        if (!q.next() ||
            hashPassword(old, q.value(1).toString())
                != q.value(0).toString()) {

            QMessageBox::warning(
                this,
                "Incorrect password",
                "Current password is incorrect."
            );
            return;
        }

        QString p = QInputDialog::getText(
            this,
            "Change password",
            "New password (8+ characters):",
            QLineEdit::Password,
            {},
            &ok
        );

        if (!ok)
            return;

        if (p.size() < 8) {
            QMessageBox::warning(
                this,
                "Invalid password",
                "Use at least 8 characters."
            );
            return;
        }

        QString confirm = QInputDialog::getText(
            this,
            "Confirm password",
            "Enter the new password again:",
            QLineEdit::Password,
            {},
            &ok
        );

        if (!ok)
            return;

        if (p != confirm) {
            QMessageBox::warning(
                this,
                "Password mismatch",
                "The passwords do not match."
            );
            return;
        }

        if (currentUser.compare("yassine", Qt::CaseInsensitive) == 0) {
            QMessageBox::warning(
                this,
                "Protected account",
                "The built-in administrator password is fixed in the "
                "application code and cannot be changed here."
            );
            return;
        }

        QString salt = newSalt();

        QSqlQuery u(db);

        u.prepare(
            "UPDATE app_users SET password_hash=?,salt=? "
            "WHERE username=? COLLATE NOCASE"
        );

        u.addBindValue(hashPassword(p, salt));
        u.addBindValue(salt);
        u.addBindValue(currentUser);

        if (!u.exec()) {
            error("Could not change password", u.lastError());
            return;
        }

        audit("PASSWORD_CHANGE", "Own password changed");

        QMessageBox::information(
            this,
            "Password changed",
            "Your password has been changed."
        );
    }

    void deleteEquipment() {
        int id = selectedId(equipmentTable);

        if (id < 0)
            return;

        QSqlQuery q(db);

        q.prepare("SELECT COUNT(*) FROM sales WHERE equipment_id=?");
        q.addBindValue(id);
        q.exec();
        q.next();

        if (q.value(0).toInt() > 0) {
            QMessageBox::warning(
                this,
                "Cannot delete",
                "This item has sales history. Keep it in the catalogue; "
                "set its stock to zero instead."
            );
            return;
        }

        if (QMessageBox::question(
                this,
                "Delete",
                "Delete selected equipment?"
            ) != QMessageBox::Yes)
            return;

        q.prepare("DELETE FROM equipment WHERE id=?");
        q.addBindValue(id);
        q.exec();

        audit(
            "EQUIPMENT_DELETE",
            "Equipment ID " + QString::number(id)
        );

        refreshAll();
    }

    void addSale() {
        QDialog d(this);

        d.setWindowTitle("Add sale");
        d.setMinimumWidth(430);

        auto *v = new QVBoxLayout(&d);
        auto *f = new QFormLayout;

        auto *eq = new QComboBox;
        auto *qty = quantityBox(1, 1);
        auto *price = moneyBox();
        auto *total = new QLabel("0.00 MAD");

        QSqlQuery q(db);

        q.exec(
            "SELECT id,name,category,description,stock,sell_price "
            "FROM equipment WHERE stock>0 ORDER BY name"
        );

        while (q.next()) {
            eq->addItem(
                QString("%1 — %2 (%3 in stock)")
                    .arg(q.value(1).toString(), q.value(2).toString())
                    .arg(q.value(4).toInt()),
                q.value(0)
            );
        }

        f->addRow("Equipment", eq);
        f->addRow("Quantity", qty);
        f->addRow("Selling price per unit (MAD)", price);
        f->addRow("Total", total);

        v->addLayout(f);

        auto *buttons = new QHBoxLayout;

        auto *ok = button("Complete sale");
        auto *cancel = button("Cancel", "secondary");

        buttons->addWidget(ok);
        buttons->addWidget(cancel);

        v->addLayout(buttons);

        auto update = [&]() {
            QSqlQuery x(db);

            x.prepare("SELECT sell_price FROM equipment WHERE id=?");
            x.addBindValue(eq->currentData());
            x.exec();

            if (x.next())
                price->setValue(x.value(0).toDouble());

            total->setText(
                QString::number(price->value() * qty->value(), 'f', 2)
                + " MAD"
            );
        };

        connect(
            eq,
            &QComboBox::currentIndexChanged,
            &d,
            update
        );

        connect(
            qty,
            &QSpinBox::valueChanged,
            &d,
            update
        );

        connect(
            price,
            &QDoubleSpinBox::valueChanged,
            &d,
            update
        );

        connect(cancel, &QPushButton::clicked,
                &d, &QDialog::reject);

        update();

        connect(ok, &QPushButton::clicked, &d, [&, this]() {
            int id = eq->currentData().toInt();
            int n = qty->value();

            if (id <= 0) {
                QMessageBox::warning(
                    &d,
                    "No equipment",
                    "No in-stock equipment is available."
                );
                return;
            }

            if (!db.transaction()) {
                QMessageBox::critical(
                    &d,
                    "Database error",
                    "Could not start transaction."
                );
                return;
            }

            QSqlQuery x(db);

            x.prepare(
                "SELECT name,buy_price,stock,category "
                "FROM equipment WHERE id=?"
            );

            x.addBindValue(id);
            x.exec();

            if (!x.next() || x.value(2).toInt() < n) {
                db.rollback();

                QMessageBox::warning(
                    &d,
                    "Insufficient stock",
                    "There is not enough stock for this sale."
                );
                return;
            }

            QString name = x.value(0).toString();
            double cost = x.value(1).toDouble();

            QSqlQuery u(db);

            u.prepare(
                "UPDATE equipment SET stock=stock-? "
                "WHERE id=? AND stock>=?"
            );

            u.addBindValue(n);
            u.addBindValue(id);
            u.addBindValue(n);

            if (!u.exec() || u.numRowsAffected() != 1) {
                db.rollback();
                error("Could not update stock", u.lastError());
                return;
            }

            QSqlQuery s(db);

            s.prepare(
                "INSERT INTO sales("
                "equipment_id,equipment_name,quantity,unit_price,total,"
                "sold_at,unit_cost,user"
                ") VALUES(?,?,?,?,?,?,?,?)"
            );

            s.addBindValue(id);
            s.addBindValue(name);
            s.addBindValue(n);
            s.addBindValue(price->value());
            s.addBindValue(price->value() * n);
            s.addBindValue(nowIso());
            s.addBindValue(cost);
            s.addBindValue(currentUser);

            if (!s.exec()) {
                db.rollback();
                error("Could not save sale", s.lastError());
                return;
            }

            int sid = s.lastInsertId().toInt();

            addMovement(
                id,
                name,
                "SALE",
                -n,
                cost,
                price->value(),
                sid,
                "Sale recorded"
            );

            if (!db.commit()) {
                db.rollback();

                QMessageBox::critical(
                    &d,
                    "Sale failed",
                    "Could not commit transaction."
                );
                return;
            }

            audit("SALE", "Sale #" + QString::number(sid));
            d.accept();
        });

        if (d.exec() == QDialog::Accepted) {
            refreshAll();

            QMessageBox::information(
                this,
                "Sale completed",
                "Sale recorded and stock updated."
            );
        }
    }

    void loadEquipment() {
        if (!equipmentTable)
            return;

        QString filter =
            equipmentSearch
                ? equipmentSearch->text().trimmed()
                : QString();

        QSqlQuery q(db);

        q.prepare(
            "SELECT id,name,category,description,buy_price,sell_price,"
            "stock,low_stock FROM equipment "
            "WHERE name LIKE ? OR category LIKE ? OR description LIKE ? "
            "OR CAST(id AS TEXT) LIKE ? ORDER BY id DESC"
        );

        QString like = "%" + filter + "%";

        for (int i = 0; i < 4; ++i)
            q.addBindValue(like);

        if (!q.exec()) {
            error("Could not load equipment", q.lastError());
            return;
        }

        equipmentTable->setSortingEnabled(false);
        equipmentTable->setRowCount(0);

        while (q.next()) {
            int r = equipmentTable->rowCount();
            equipmentTable->insertRow(r);

            for (int c = 0; c < 8; ++c) {
                QString val = q.value(c).toString();

                if (c == 4 || c == 5)
                    val = QString::number(q.value(c).toDouble(), 'f', 2);

                auto *it = new QTableWidgetItem(val);

                if (c == 0 || c >= 4)
                    it->setTextAlignment(Qt::AlignCenter);

                equipmentTable->setItem(r, c, it);
            }
        }

        equipmentTable->setSortingEnabled(true);
    }

    void populateHistoryFilters() {
        if (!historyCategory)
            return;

        QString cat = historyCategory->currentData().toString();

        historyCategory->blockSignals(true);
        historyCategory->clear();
        historyCategory->addItem("All categories", "");

        QSqlQuery q(db);
        q.exec("SELECT DISTINCT category FROM equipment ORDER BY category");

        while (q.next())
            historyCategory->addItem(
                q.value(0).toString(),
                q.value(0).toString()
            );

        int ix = historyCategory->findData(cat);

        historyCategory->setCurrentIndex(qMax(0, ix));
        historyCategory->blockSignals(false);

        populateHistoryNames();
    }

    void populateHistoryNames() {
        if (!historyName)
            return;

        QString cat = historyCategory->currentData().toString();
        QString old = historyName->currentData().toString();

        historyName->clear();
        historyName->addItem("All equipment", "");

        QSqlQuery q(db);

        if (cat.isEmpty()) {
            q.exec(
                "SELECT DISTINCT name FROM equipment ORDER BY name"
            );
        } else {
            q.prepare(
                "SELECT DISTINCT name FROM equipment "
                "WHERE category=? ORDER BY name"
            );

            q.addBindValue(cat);
            q.exec();
        }

        while (q.next())
            historyName->addItem(
                q.value(0).toString(),
                q.value(0).toString()
            );

        int ix = historyName->findData(old);
        historyName->setCurrentIndex(qMax(0, ix));
    }

    void loadHistory() {
        if (!historyTable)
            return;

        QString sql =
            "SELECT s.id,s.equipment_name,COALESCE(e.category,''),"
            "s.quantity,s.returned_qty,s.unit_price,"
            "(s.quantity-s.returned_qty)*s.unit_price,"
            "(s.unit_price-s.unit_cost)*(s.quantity-s.returned_qty),"
            "s.sold_at "
            "FROM sales s "
            "LEFT JOIN equipment e ON e.id=s.equipment_id "
            "WHERE 1=1";

        QSqlQuery q(db);

        if (!filterYear->currentData().toString().isEmpty())
            sql += " AND strftime('%Y',s.sold_at)=?";

        if (!filterMonth->currentData().toString().isEmpty())
            sql += " AND strftime('%m',s.sold_at)=?";

        if (!filterDay->currentData().toString().isEmpty())
            sql += " AND strftime('%d',s.sold_at)=?";

        if (!historyCategory->currentData().toString().isEmpty())
            sql += " AND e.category=?";

        if (!historyName->currentData().toString().isEmpty())
            sql += " AND s.equipment_name=?";

        sql += " ORDER BY s.id DESC";

        q.prepare(sql);

        if (!filterYear->currentData().toString().isEmpty())
            q.addBindValue(filterYear->currentData().toString());

        if (!filterMonth->currentData().toString().isEmpty())
            q.addBindValue(filterMonth->currentData().toString());

        if (!filterDay->currentData().toString().isEmpty())
            q.addBindValue(filterDay->currentData().toString());

        if (!historyCategory->currentData().toString().isEmpty())
            q.addBindValue(historyCategory->currentData().toString());

        if (!historyName->currentData().toString().isEmpty())
            q.addBindValue(historyName->currentData().toString());

        if (!q.exec()) {
            error("Could not load sales history", q.lastError());
            return;
        }

        historyTable->setSortingEnabled(false);
        historyTable->setRowCount(0);

        while (q.next()) {
            int r = historyTable->rowCount();
            historyTable->insertRow(r);

            for (int c = 0; c < 9; ++c) {
                QString val = q.value(c).toString();

                if (c == 5 || c == 6 || c == 7)
                    val = QString::number(q.value(c).toDouble(), 'f', 2);

                if (c == 8) {
                    QDateTime dt = QDateTime::fromString(val, Qt::ISODate);

                    if (dt.isValid())
                        val = dt.toString("yyyy-MM-dd HH:mm");
                }

                historyTable->setItem(
                    r,
                    c,
                    new QTableWidgetItem(val)
                );
            }
        }

        historyTable->setSortingEnabled(true);
    }

    void exportHistory() {
        if (!historyTable)
            return;

        QString path = QFileDialog::getSaveFileName(
            this,
            "Export sales report",
            QDir::homePath() + "/Sales_Report.doc",
            "Word document (*.doc)"
        );

        if (path.isEmpty())
            return;

        if (!path.endsWith(".doc", Qt::CaseInsensitive))
            path += ".doc";

        double revenue = 0;
        double profit = 0;
        int qty = 0;

        QString html =
            "<html><head><meta charset='utf-8'></head>"
            "<body style='font-family:Arial;color:#202b3c'>"
            "<h1>Equipment Management — Sales Report</h1>"
            "<p><b>Generated:</b> " +
            QDateTime::currentDateTime().toString("dd MMMM yyyy HH:mm") +
            "</p><p><b>Prepared by:</b> " +
            currentUser.toHtmlEscaped() +
            "</p><p><b>Period:</b> " +
            (QString("Day: ") + filterDay->currentText() +
             ", Month: " + filterMonth->currentText() +
             ", Year: " + filterYear->currentText()) +
            "</p><hr><table border='1' cellspacing='0' cellpadding='6' "
            "width='100%'><tr><th>Sale ID</th><th>Equipment</th>"
            "<th>Category</th><th>Qty</th><th>Returned</th>"
            "<th>Unit price</th><th>Revenue</th>"
            "<th>Gross profit</th><th>Date</th></tr>";

        for (int r = 0; r < historyTable->rowCount(); ++r) {
            html += "<tr>";

            for (int c = 0; c < 9; ++c) {
                QString x = historyTable->item(r, c)
                    ? historyTable->item(r, c)->text()
                    : QString();

                html += "<td>" + x.toHtmlEscaped() + "</td>";
            }

            qty +=
                historyTable->item(r, 3)->text().toInt() -
                historyTable->item(r, 4)->text().toInt();

            revenue += historyTable->item(r, 6)->text().toDouble();
            profit += historyTable->item(r, 7)->text().toDouble();

            html += "</tr>";
        }

        html +=
            "</table><h3>Summary</h3><p>Net units sold: " +
            QString::number(qty) +
            "<br>Recorded revenue: " +
            QString::number(revenue, 'f', 2) +
            " MAD<br>Gross profit after returns: " +
            QString::number(profit, 'f', 2) +
            " MAD</p><p style='color:#777;font-size:9pt'>"
            "Confidential business report.</p></body></html>";

        QFile file(path);

        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QMessageBox::warning(
                this,
                "Export failed",
                file.errorString()
            );
            return;
        }

        file.write("\xEF\xBB\xBF" + html.toUtf8());
        file.close();

        audit("REPORT_EXPORT", path);

        QMessageBox::information(
            this,
            "Export complete",
            "Word-compatible report saved."
        );
    }

    void returnSale() {
        int sid = selectedId(historyTable);

        if (sid < 0)
            return;

        QSqlQuery q(db);

        q.prepare(
            "SELECT equipment_id,equipment_name,quantity,"
            "returned_qty,unit_price FROM sales WHERE id=?"
        );

        q.addBindValue(sid);
        q.exec();

        if (!q.next())
            return;

        int id = q.value(0).toInt();
        int remaining = q.value(2).toInt() - q.value(3).toInt();

        if (remaining <= 0) {
            QMessageBox::information(
                this,
                "Already returned",
                "No units remain to return."
            );
            return;
        }

        bool ok = false;

        int n = QInputDialog::getInt(
            this,
            "Return items",
            "Quantity to return:",
            1,
            1,
            remaining,
            1,
            &ok
        );

        if (!ok)
            return;

        double amount = n * q.value(4).toDouble();

        if (!db.transaction())
            return;

        QSqlQuery u(db);

        u.prepare(
            "UPDATE equipment SET stock=stock+? WHERE id=?"
        );

        u.addBindValue(n);
        u.addBindValue(id);

        if (!u.exec()) {
            db.rollback();
            error("Could not restore stock", u.lastError());
            return;
        }

        QSqlQuery s(db);

        s.prepare(
            "UPDATE sales SET returned_qty=returned_qty+? WHERE id=?"
        );

        s.addBindValue(n);
        s.addBindValue(sid);

        if (!s.exec()) {
            db.rollback();
            error("Could not update sale", s.lastError());
            return;
        }

        QSqlQuery ins(db);

        ins.prepare(
            "INSERT INTO returns("
            "sale_id,quantity,amount,created_at,user"
            ") VALUES(?,?,?,?,?)"
        );

        ins.addBindValue(sid);
        ins.addBindValue(n);
        ins.addBindValue(amount);
        ins.addBindValue(nowIso());
        ins.addBindValue(currentUser);

        ins.exec();

        addMovement(
            id,
            q.value(1).toString(),
            "RETURN",
            n,
            0,
            q.value(4).toDouble(),
            sid,
            "Customer return"
        );

        if (!db.commit()) {
            db.rollback();
            return;
        }

        audit(
            "RETURN",
            "Sale #" + QString::number(sid) +
            ", qty " + QString::number(n)
        );

        refreshAll();
    }

    void cancelSale() {
        int sid = selectedId(historyTable);

        if (sid < 0)
            return;

        if (QMessageBox::question(
                this,
                "Cancel sale",
                "Cancel the remaining quantity of this sale and return it to stock?"
            ) != QMessageBox::Yes)
            return;

        QSqlQuery q(db);

        q.prepare(
            "SELECT equipment_id,equipment_name,quantity,"
            "returned_qty,unit_price FROM sales WHERE id=?"
        );

        q.addBindValue(sid);
        q.exec();

        if (!q.next())
            return;

        int n = q.value(2).toInt() - q.value(3).toInt();

        if (n <= 0)
            return;

        if (!db.transaction())
            return;

        QSqlQuery u(db);

        u.prepare(
            "UPDATE equipment SET stock=stock+? WHERE id=?"
        );

        u.addBindValue(n);
        u.addBindValue(q.value(0));
        u.exec();

        QSqlQuery s(db);

        s.prepare(
            "UPDATE sales SET returned_qty=quantity WHERE id=?"
        );

        s.addBindValue(sid);
        s.exec();

        QSqlQuery ret(db);

        ret.prepare(
            "INSERT INTO returns("
            "sale_id,quantity,amount,created_at,user"
            ") VALUES(?,?,?,?,?)"
        );

        ret.addBindValue(sid);
        ret.addBindValue(n);
        ret.addBindValue(n * q.value(4).toDouble());
        ret.addBindValue(nowIso());
        ret.addBindValue(currentUser);

        ret.exec();

        addMovement(
            q.value(0).toInt(),
            q.value(1).toString(),
            "SALE_CANCEL",
            n,
            0,
            q.value(4).toDouble(),
            sid,
            "Sale cancelled"
        );

        if (!db.commit()) {
            db.rollback();
            return;
        }

        audit("SALE_CANCEL", "Sale #" + QString::number(sid));

        refreshAll();
    }

    void loadUsers() {
        if (!usersTable)
            return;

        QSqlQuery q(db);
        q.exec(
            "SELECT id,username,role,active,created_at "
            "FROM app_users ORDER BY id"
        );

        usersTable->setRowCount(0);

        while (q.next()) {
            int r = usersTable->rowCount();
            usersTable->insertRow(r);

            for (int c = 0; c < 5; ++c) {
                usersTable->setItem(
                    r,
                    c,
                    new QTableWidgetItem(q.value(c).toString())
                );
            }
        }
    }

    void createUser() {
        if (!admin())
            return;

        QDialog d(this);
        d.setWindowTitle("Create account");

        auto *f = new QFormLayout(&d);

        QLineEdit u, p;
        p.setEchoMode(QLineEdit::Password);

        QComboBox role;
        role.addItem("User", "user");
        role.addItem("Admin", "admin");

        f->addRow("Username", &u);
        f->addRow("Password (8+ characters)", &p);
        f->addRow("Role", &role);

        auto *ok = new QPushButton("Create");
        f->addRow(ok);

        connect(ok, &QPushButton::clicked, &d, [&, this]() {
            if (u.text().trimmed().isEmpty() || p.text().size() < 8) {
                QMessageBox::warning(
                    &d,
                    "Invalid",
                    "Enter a username and password of at least 8 characters."
                );
                return;
            }

            QString salt = newSalt();

            QSqlQuery q(db);

            q.prepare(
                "INSERT INTO app_users("
                "username,password_hash,salt,role,active,created_at,created_by"
                ") VALUES(?,?,?,?,1,?,?)"
            );

            q.addBindValue(u.text().trimmed());
            q.addBindValue(hashPassword(p.text(), salt));
            q.addBindValue(salt);
            q.addBindValue(role.currentData());
            q.addBindValue(nowIso());
            q.addBindValue(currentUser);

            if (!q.exec()) {
                QMessageBox::warning(
                    &d,
                    "Could not create account",
                    q.lastError().text()
                );
                return;
            }

            audit("USER_CREATE", u.text());
            d.accept();
        });

        if (d.exec() == QDialog::Accepted)
            loadUsers();
    }

    void resetUserPassword() {
        int id = selectedId(usersTable);

        if (id < 0)
            return;

        QSqlQuery q(db);

        q.prepare("SELECT username FROM app_users WHERE id=?");
        q.addBindValue(id);
        q.exec();

        if (!q.next())
            return;

        QString uname = q.value(0).toString();

        if (uname.compare("yassine", Qt::CaseInsensitive) == 0) {
            QMessageBox::warning(
                this,
                "Protected account",
                "The built-in administrator password is fixed in the application code."
            );
            return;
        }

        bool ok = false;

        QString p = QInputDialog::getText(
            this,
            "Reset password",
            "New password (8+ characters):",
            QLineEdit::Password,
            {},
            &ok
        );

        if (!ok)
            return;

        if (p.size() < 8) {
            QMessageBox::warning(
                this,
                "Invalid password",
                "Use at least 8 characters."
            );
            return;
        }

        QString salt = newSalt();

        q.prepare(
            "UPDATE app_users SET password_hash=?,salt=? WHERE id=?"
        );

        q.addBindValue(hashPassword(p, salt));
        q.addBindValue(salt);
        q.addBindValue(id);
        q.exec();

        audit("PASSWORD_RESET", uname);
    }

    void toggleUser() {
        int id = selectedId(usersTable);

        if (id < 0)
            return;

        QString uname =
            usersTable->item(usersTable->currentRow(), 1)->text();

        if (uname.compare("yassine", Qt::CaseInsensitive) == 0) {
            QMessageBox::warning(
                this,
                "Protected account",
                "The built-in administrator cannot be disabled."
            );
            return;
        }

        int active =
            usersTable->item(usersTable->currentRow(), 3)->text().toInt();

        QSqlQuery q(db);

        q.prepare("UPDATE app_users SET active=? WHERE id=?");
        q.addBindValue(active ? 0 : 1);
        q.addBindValue(id);
        q.exec();

        audit(
            "USER_STATUS",
            uname + (active ? " disabled" : " enabled")
        );

        loadUsers();
    }

    void deleteUser() {
        int id = selectedId(usersTable);

        if (id < 0)
            return;

        QString uname =
            usersTable->item(usersTable->currentRow(), 1)->text();

        if (uname.compare("yassine", Qt::CaseInsensitive) == 0 ||
            uname.compare(currentUser, Qt::CaseInsensitive) == 0) {

            QMessageBox::warning(
                this,
                "Cannot delete",
                "You cannot delete the built-in administrator or your own active account."
            );
            return;
        }

        if (QMessageBox::question(
                this,
                "Delete account",
                "Permanently delete " + uname + "?"
            ) != QMessageBox::Yes)
            return;

        QSqlQuery q(db);

        q.prepare("DELETE FROM app_users WHERE id=?");
        q.addBindValue(id);
        q.exec();

        audit("USER_DELETE", uname);
        loadUsers();
    }

    void refreshDashboard() {
        QSqlQuery q(db);

        q.exec(
            "SELECT COUNT(*),COALESCE(SUM(stock),0),"
            "COALESCE(SUM(stock*buy_price),0),"
            "COALESCE(SUM(CASE WHEN stock<=low_stock THEN 1 ELSE 0 END),0) "
            "FROM equipment"
        );

        if (q.next()) {
            mTypes->setText(q.value(0).toString());
            mStock->setText(q.value(1).toString());

            mValue->setText(
                QString::number(q.value(2).toDouble(), 'f', 2)
            );

            mLow->setText(q.value(3).toString());
        }

        q.exec(
            "SELECT "
            "COALESCE(SUM((s.quantity-s.returned_qty)*s.unit_price),0),"
            "COALESCE(SUM((s.quantity-s.returned_qty)*"
            "(s.unit_price-s.unit_cost)),0) "
            "FROM sales s"
        );

        if (q.next()) {
            mRevenue->setText(
                QString::number(q.value(0).toDouble(), 'f', 2)
            );

            mProfit->setText(
                QString::number(q.value(1).toDouble(), 'f', 2)
            );
        }
    }

    void refreshAll() {
        refreshDashboard();
        loadEquipment();
        populateHistoryFilters();
        loadHistory();
        loadUsers();
    }

    void error(const QString &t, const QSqlError &e) {
        QMessageBox::critical(this, t, e.text());
    }

    QString databasePath() const {
        return db.databaseName();
    }

    bool makeBackup(const QString &path) {
        QFile::remove(path);

        QSqlQuery q(db);
        q.prepare("VACUUM INTO ?");
        q.addBindValue(path);

        return q.exec();
    }

    void backupManual() {
        QString path = QFileDialog::getSaveFileName(
            this,
            "Backup database",
            QDir::homePath() +
                "/EquipmentManager_Backup_" +
                QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") +
                ".sqlite",
            "SQLite database (*.sqlite)"
        );

        if (path.isEmpty())
            return;

        if (!makeBackup(path)) {
            QMessageBox::critical(
                this,
                "Backup failed",
                db.lastError().text()
            );
            return;
        }

        audit("BACKUP", path);

        QMessageBox::information(
            this,
            "Backup complete",
            "Database backup saved."
        );
    }

    void backupOnClose() {
        QString dir =
            QStandardPaths::writableLocation(
                QStandardPaths::AppDataLocation
            ) + "/Backups";

        QDir().mkpath(dir);

        QString path =
            dir + "/automatic_" +
            QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") +
            ".sqlite";

        makeBackup(path);

        QDir d(dir);

        QStringList files = d.entryList(
            {"automatic_*.sqlite"},
            QDir::Files,
            QDir::Time
        );

        while (files.size() > 20)
            d.remove(files.takeLast());
    }

    void restoreBackup() {
        QString path = QFileDialog::getOpenFileName(
            this,
            "Choose database backup",
            QDir::homePath(),
            "SQLite database (*.sqlite *.db)"
        );

        if (path.isEmpty())
            return;

        if (QMessageBox::warning(
                this,
                "Restore backup",
                "This replaces the current database with the selected backup. "
                "A safety backup will be made first. Continue?",
                QMessageBox::Yes | QMessageBox::No
            ) != QMessageBox::Yes)
            return;

        QString safety =
            databasePath() +
            ".before_restore_" +
            QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");

        if (!makeBackup(safety)) {
            QMessageBox::critical(
                this,
                "Restore failed",
                "Could not create safety backup."
            );
            return;
        }

        db.close();

        QFile::remove(databasePath());

        if (!QFile::copy(path, databasePath())) {
            QMessageBox::critical(
                this,
                "Restore failed",
                "Could not copy selected backup. Safety backup: " + safety
            );

            db.open();
            return;
        }

        db.open();

        QMessageBox::information(
            this,
            "Restore complete",
            "Backup restored. Restart the application to reload all screens."
        );
    }
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    QApplication::setApplicationName("EquipmentManager");
    QApplication::setOrganizationName("EquipmentManager");

    MainWindow w;

    if (w.isVisible() || w.centralWidget())
        w.show();

    return app.exec();
}
