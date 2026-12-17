#include "book.hpp"
#include <aria/adapters/qt6/qt_adapter.hpp>
#include <aria/binding/binding_engine.hpp>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QTemporaryDir>
#include <QTimer>
#include <QVBoxLayout>
#include <iostream>
#include <memory>
#include <set>

namespace {
using namespace story;
using namespace aria::adapters::qt6;
QString q(const std::string& s) {
    return QString::fromStdString(s);
}
QLabel* label(const QString& text, const char* style = "field") {
    auto* x = new QLabel(text);
    x->setObjectName(style);
    x->setTextFormat(Qt::PlainText);
    return x;
}
class Editor final : public QWidget {
    BookFeature f;
    std::shared_ptr<QtAdapter> adapter = std::make_shared<QtAdapter>();
    aria::binding::BindingEngine binding{adapter};
    std::vector<aria::Subscription> watches;
    // Native undo history belongs to one character, never to the next one.
    void resetHistory() {
        for (auto* field : findChildren<QLineEdit*>()) {
            if (field != search && (field->isUndoAvailable() || field->isRedoAvailable())) {
                const QSignalBlocker guard(field);
                field->setText(field->text());
            }
        }
        for (auto* field : findChildren<QPlainTextEdit*>())
            field->document()->clearUndoRedoStacks();
    }
    QListWidget* list = new QListWidget;
    QComboBox *sects = new QComboBox, *tags = new QComboBox;
    QLabel *count = label("", "mini"), *heading = label("", "title"), *state = label("", "mini");
    QLineEdit *search = nullptr, *name = nullptr, *sect = nullptr, *tagEdit = nullptr;
    QPlainTextEdit* history = new QPlainTextEdit;
    QPushButton *save = new QPushButton("保存"), *remove = new QPushButton("删除人物"),
                *add = new QPushButton("新建人物");
    QLineEdit* field(Text& source, const QString& hint) {
        auto* input = new QLineEdit;
        input->setPlaceholderText(hint);
        input->setMaxLength(1000000);
        binding.bind_text(source, adapter->view_for(input));
        return input;
    }
    QPlainTextEdit* area(Text& source, const QString& hint, QPlainTextEdit* input) {
        input->setPlaceholderText(hint);
        input->setTabChangesFocus(true);
        binding.bind_text(source, adapter->view_for(input));
        return input;
    }
    void status() {
        heading->setText(
            f.selected() ? QString("人物档案  /  %1").arg(qulonglong(f.selected()), 3, 10, QChar('0'))
                         : QString("新建人物"));
        state->setText(f.dirty.get() ? (trim(f.name.get()).empty() ? "请填写姓名" : "尚未保存")
                                     : (f.selected() ? "已保存至本机" : "仅保存在本机"));
        remove->setEnabled(f.erase.can_execute());
        setWindowTitle((f.dirty.get() ? QString("* ") : QString()) + QString("人物簿"));
    }
    void fill(QComboBox* box, const QString& all, const std::set<std::string>& values, Text& filter) {
        QSignalBlocker guard(box);
        box->clear();
        box->addItem(all, QString());
        for (const auto& value : values)
            if (!value.empty())
                box->addItem(q(value), q(value));
        int found = box->findData(q(filter.get()));
        box->setCurrentIndex(found > 0 ? found : 0);
        if (found < 0)
            filter.set("");
    }
    void filters() {
        std::set<std::string> factions, labels;
        for (const auto& row : f.book().rows) {
            factions.insert(row.sect);
            for (auto& s : split_tags(row.tags))
                labels.insert(s);
        }
        fill(sects, "全部门派", factions, f.sect_filter);
        fill(tags, "全部标签", labels, f.tag_filter);
    }
    void refresh() {
        QSignalBlocker guard(list);
        list->clear();
        const auto ids = f.visible.get();
        for (auto id : ids) {
            const auto& r = f.at(id);
            auto desc = QStringList{q(r.sect), q(r.realm)};
            desc.removeAll("");
            auto* item = new QListWidgetItem(
                q(r.name) + QString("   ·   %1\n").arg(qulonglong(id)) + desc.join("   /   "), list);
            item->setData(Qt::UserRole, QVariant::fromValue(qulonglong(id)));
            item->setSizeHint(QSize(0, 62));
            if (id == f.selected())
                list->setCurrentItem(item);
        }
        count->setText(
            QString("人物  %1 / %2").arg(qulonglong(ids.size())).arg(qulonglong(f.book().rows.size())));
        if (ids.empty()) {
            auto* item = new QListWidgetItem(
                f.book().rows.empty() ? "还没有人物，填写右侧档案开始" : "未找到人物，请调整筛选", list);
            item->setFlags(Qt::NoItemFlags);
        }
        status();
    }
    Leave decision() {
        if (!f.dirty.get())
            return Leave::cancel;
        QMessageBox dialog(QMessageBox::Question, "未保存的修改", "要先保存当前人物吗？",
                           QMessageBox::NoButton, this);
        auto* yes = dialog.addButton("保存", QMessageBox::AcceptRole);
        auto* no = dialog.addButton("放弃修改", QMessageBox::DestructiveRole);
        dialog.addButton("取消", QMessageBox::RejectRole);
        dialog.setDefaultButton(yes);
        dialog.exec();
        return dialog.clickedButton() == yes  ? Leave::save
               : dialog.clickedButton() == no ? Leave::discard
                                              : Leave::cancel;
    }
    bool report() {
        if (f.error.get().empty())
            return true;
        QMessageBox::warning(this, "未写入文件", q(f.error.get()));
        return false;
    }
    void navigate(Id id) {
        const auto choice = decision();
        if (!f.select(id, choice)) {
            if (choice == Leave::save)
                report();
            refresh();
            return;
        }
        resetHistory();
        if (!id) {
            search->clear();
            sects->setCurrentIndex(0);
            tags->setCurrentIndex(0);
            name->setFocus();
        }
        filters();
        refresh();
    }
    void selectFromList(Id id) {
        if (id == f.selected())
            return;
        if (f.dirty.get()) {
            // Changing selection with a dirty draft may rebuild the list. Do that
            // only once Qt has finished notifying listeners about the old items.
            QTimer::singleShot(0, this, [this, id] {
                auto* item = list->currentItem();
                if (item && item->data(Qt::UserRole).toULongLong() == id)
                    navigate(id);
            });
        } else if (f.select(id)) {
            resetHistory();
            status();
        }
    }
    void closeEvent(QCloseEvent* e) override {
        const auto choice = decision();
        if (f.leave(choice))
            e->accept();
        else {
            if (choice == Leave::save)
                report();
            e->ignore();
        }
    }

  public:
    explicit Editor(std::filesystem::path path) : f(std::move(path)) {
        resize(1000, 710);
        setMinimumSize(825, 610);
        setObjectName("book");
        setStyleSheet(R"(
            QWidget#book{background:#fffefa;} QWidget#rail{background:#f0f3ee;border-right:1px solid #dce4dd;}
            QLabel,QLineEdit,QPlainTextEdit,QComboBox,QListWidget,QPushButton{color:#203a34;font-size:14px;}
            QLabel#brand{font-family:'Songti SC','STSong','SimSun',serif;font-size:30px;font-weight:700;}
            QLabel#title{font-size:20px;font-weight:600;} QLabel#field{font-size:13px;font-weight:600;color:#435951;}
            QLabel#mini{font-size:12px;color:#59726c;} QLabel#mark{background:#b7563f;color:white;font-weight:600;border-radius:5px;}
            QLineEdit,QPlainTextEdit,QComboBox{border:1px solid #d7e1da;background:#ffffff;border-radius:7px;padding:8px;selection-background-color:#a6d5c1;selection-color:#16382d;}
            QLineEdit:focus,QPlainTextEdit:focus,QComboBox:focus{border:1px solid #30735e;}
            QPushButton{background:#ffffff;border:1px solid #d5e0d8;border-radius:7px;padding:8px 14px;}
            QPushButton:hover{background:#e1eee7;} QPushButton#primary{background:#205b4c;color:#fff;border:none;padding:10px 22px;font-weight:600;}
            QPushButton#primary:hover{background:#164538;} QPushButton#primary:disabled{background:#d8e2db;color:#60766d;}
            QPushButton#delete{color:#a24b3e;background:transparent;border:none;} QPushButton#delete:disabled{color:#aebcb7;}
            QListWidget{border:none;background:transparent;outline:none;} QListWidget::item{padding:4px 12px;margin:2px 0;border-radius:8px;}
            QListWidget::item:hover{background:#e4eae4;} QListWidget::item:selected{background:#d0e5da;color:#123a30;}
            QComboBox QAbstractItemView{background:white;color:#203a34;selection-background-color:#d0e5da;selection-color:#123a30;}
        )");
        auto* root = new QHBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);
        auto* side = new QWidget;
        side->setObjectName("rail");
        side->setFixedWidth(292);
        root->addWidget(side);
        auto* rail = new QVBoxLayout(side);
        rail->setContentsMargins(20, 26, 20, 20);
        rail->setSpacing(12);
        auto* mast = new QHBoxLayout;
        auto* mark = label("卷", "mark");
        mark->setFixedSize(28, 30);
        mark->setAlignment(Qt::AlignCenter);
        mast->addWidget(mark);
        mast->addSpacing(4);
        mast->addWidget(label("人物簿", "brand"));
        mast->addStretch();
        rail->addLayout(mast);
        search = field(f.query, "搜索姓名、关系或经历");
        search->setClearButtonEnabled(true);
        rail->addWidget(search);
        auto* pickers = new QHBoxLayout;
        for (auto* box : {sects, tags}) {
            box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            pickers->addWidget(box, 1);
        }
        rail->addLayout(pickers);
        auto* line = new QHBoxLayout;
        line->addWidget(count);
        line->addStretch();
        auto* reset = new QPushButton("清除筛选");
        line->addWidget(reset);
        rail->addLayout(line);
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setTextElideMode(Qt::ElideRight);
        rail->addWidget(list, 1);
        add->setObjectName("primary");
        rail->addWidget(add);
        auto* page = new QVBoxLayout;
        page->setContentsMargins(34, 28, 34, 22);
        page->setSpacing(10);
        root->addLayout(page, 1);
        auto* top = new QHBoxLayout;
        top->addWidget(heading);
        top->addStretch();
        top->addWidget(state);
        page->addLayout(top);
        page->addSpacing(8);
        auto* grid = new QGridLayout;
        grid->setHorizontalSpacing(14);
        grid->setVerticalSpacing(7);
        auto append = [&](int col, const QString& title, Text& value, const QString& hint) {
            auto* input = field(value, hint);
            auto* caption = label(title);
            caption->setBuddy(input);
            input->setAccessibleName(title);
            grid->addWidget(caption, 0, col);
            grid->addWidget(input, 1, col);
            grid->setColumnStretch(col, 1);
            return input;
        };
        name = append(0, "姓名 *", f.name, "人物姓名");
        append(1, "境界", f.realm, "例如：筑基");
        sect = append(2, "所属门派", f.sect, "门派或阵营");
        page->addLayout(grid);
        page->addWidget(label("标签"));
        tagEdit = field(f.tags, "用逗号分隔，例如：剑修，主角");
        page->addWidget(tagEdit);
        page->addWidget(label("人物关系"));
        auto* ties = area(f.relations, "记录师承、盟友、宿敌与因缘", new QPlainTextEdit);
        ties->setMinimumHeight(68);
        page->addWidget(ties, 1);
        page->addWidget(label("经历与伏笔"));
        area(f.history, "初次登场、关键事件、尚未揭开的秘密……", history);
        history->setMinimumHeight(100);
        page->addWidget(history, 3);
        auto* bottom = new QHBoxLayout;
        auto* exportButton = new QPushButton("导出副本");
        auto* revert = new QPushButton("还原");
        auto* openBook = new QPushButton("打开人物簿");
        connect(openBook, &QPushButton::clicked, this, [this] {
            auto path = QFileDialog::getOpenFileName(this, "打开本地人物簿", QString(), "JSON (*.json)");
            if (path.isEmpty())
                return;
            try {
                auto* other = new Editor(std::filesystem::path(path.toStdU16String()));
                other->setAttribute(Qt::WA_DeleteOnClose);
                other->show();
            } catch (const std::exception& ex) {
                QMessageBox::warning(this, "无法打开", QString::fromUtf8(ex.what()));
            }
        });
        rail->addWidget(openBook);
        auto fileName = f.path().filename().u8string();
        auto* where = label(QString::fromUtf8(reinterpret_cast<const char*>(fileName.data()),
                                              qsizetype(fileName.size())),
                            "mini");
        where->setToolTip(QString::fromStdU16String(f.path().u16string()));
        where->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        rail->addWidget(where);
        remove->setObjectName("delete");
        save->setObjectName("primary");
        bottom->addWidget(remove);
        bottom->addStretch();
        bottom->addWidget(exportButton);
        bottom->addWidget(revert);
        bottom->addWidget(save);
        page->addLayout(bottom);
        binding.bind_command(f.save, adapter->view_for(save));
        binding.bind_enabled(f.dirty, adapter->view_for(revert));
        watches.push_back(f.dirty.on_changed([this](bool) { status(); }));
        watches.push_back(f.name.on_changed([this](const auto&) { status(); }));
        watches.push_back(f.visible.on_changed([this](const auto&) { refresh(); }));
        connect(save, &QPushButton::clicked, this, [this] {
            if (report()) {
                filters();
                refresh();
            }
        });
        connect(add, &QPushButton::clicked, this, [this] { navigate(0); });
        connect(list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
            if (!item || !item->data(Qt::UserRole).isValid())
                return;
            selectFromList(item->data(Qt::UserRole).toULongLong());
        });
        connect(sects, &QComboBox::currentIndexChanged, this,
                [this] { f.sect_filter.set(sects->currentData().toString().toStdString()); });
        connect(tags, &QComboBox::currentIndexChanged, this,
                [this] { f.tag_filter.set(tags->currentData().toString().toStdString()); });
        connect(reset, &QPushButton::clicked, this, [this] {
            search->clear();
            sects->setCurrentIndex(0);
            tags->setCurrentIndex(0);
        });
        connect(revert, &QPushButton::clicked, this, [this] {
            if (QMessageBox::question(this, "还原", "放弃本次尚未保存的编辑？",
                                      QMessageBox::Yes | QMessageBox::Cancel,
                                      QMessageBox::Cancel) == QMessageBox::Yes) {
                f.leave(Leave::discard);
                refresh();
            }
        });
        connect(remove, &QPushButton::clicked, this, [this] {
            if (QMessageBox::question(this, "确认删除",
                                      QString("删除编号 %1 的「%2」？此操作不能撤销。")
                                          .arg(qulonglong(f.selected()))
                                          .arg(q(f.name.get())),
                                      QMessageBox::Yes | QMessageBox::Cancel,
                                      QMessageBox::Cancel) != QMessageBox::Yes)
                return;
            f.erase.execute();
            if (report())
                resetHistory();
            filters();
            refresh();
        });
        connect(exportButton, &QPushButton::clicked, this, [this] {
            if (f.dirty.get()) {
                const auto choice = decision();
                if (!f.leave(choice)) {
                    if (choice == Leave::save)
                        report();
                    return;
                }
                filters();
                refresh();
            }
            auto path = QFileDialog::getSaveFileName(this, "导出完整人物簿到新文件", "人物簿副本.json",
                                                     "JSON (*.json)");
            if (path.isEmpty())
                return;
            try {
                f.export_copy(path.toStdU16String());
                state->setText("已导出副本");
            } catch (const std::exception& e) {
                QMessageBox::warning(this, "导出失败", QString::fromUtf8(e.what()));
            }
        });
        connect(new QShortcut(QKeySequence::Save, this), &QShortcut::activated, save,
                &QPushButton::click);
        connect(new QShortcut(QKeySequence::New, this), &QShortcut::activated, add, &QPushButton::click);
        connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, [this] {
            search->setFocus();
            search->selectAll();
        });
        filters();
        refresh();
    }
    ~Editor() override {
        QObject::disconnect(list, nullptr, this, nullptr);
        watches.clear();
        binding.clear();
    }
    int smoke() {
        if (!f.book().rows.empty())
            return 10;
        name->setText("沈舟");
        sect->setText("云岫");
        tagEdit->setText("主角，剑修");
        history->setPlainText("归山");
        if (!save->isEnabled())
            return 11;
        save->click();
        auto first = f.selected();
        if (!first || f.dirty.get())
            return 12;
        add->click();
        name->setText("沈舟");
        sect->setText("太虚");
        save->click();
        if (list->count() != 2 || f.selected() == first)
            return 13;
        list->setCurrentRow(0);
        if (f.selected() != first || history->toPlainText() != "归山")
            return 14;
        auto cursor = history->textCursor();
        cursor.setPosition(1);
        history->setTextCursor(cursor);
        history->insertPlainText("青");
        if (f.history.get() != "归青山" || history->textCursor().position() != 2)
            return 15;
        history->undo();
        if (f.dirty.get())
            return 16;
        search->setText("归山");
        if (f.visible.get() != std::vector<Id>{first})
            return 17;
        search->clear();
        tags->setCurrentIndex(tags->findText("剑修"));
        if (f.visible.get() != std::vector<Id>{first})
            return 18;
        tags->setCurrentIndex(0);
        sects->setCurrentIndex(sects->findText("云岫"));
        if (f.visible.get() != std::vector<Id>{first})
            return 19;
        return BookFeature(f.path()).book() == f.book() ? 0 : 20;
    }
};
} // namespace
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setApplicationName("人物簿");
    app.setStyle("Fusion");
    auto args = app.arguments();
    bool smoke = args.contains("--smoke");
    try {
        std::unique_ptr<QTemporaryDir> temp;
        std::filesystem::path path;
        if (smoke) {
            temp = std::make_unique<QTemporaryDir>();
            if (!temp->isValid())
                return 21;
            path = std::filesystem::path(temp->path().toStdU16String()) / "smoke.json";
        } else if (args.size() == 3 && args.at(1) == "--file")
            path = args.at(2).toStdU16String();
        else if (args.size() == 1)
            path = default_path();
        else
            return 2;
        Editor window(path);
        window.show();
        if (smoke)
            QTimer::singleShot(0, &window, [&] {
                int code = window.smoke();
                std::cout << "desktop smoke: " << code << '\n';
                app.exit(code);
            });
        return app.exec();
    } catch (const std::exception& e) {
        if (!smoke)
            QMessageBox::critical(nullptr, "无法打开人物簿", QString::fromUtf8(e.what()));
        std::cerr << e.what() << '\n';
        return 1;
    }
}
