#pragma once

#include <QHBoxLayout>
#include <QLabel>
#include <QRegion>
#include <QSizePolicy>
#include <QSlider>
#include <QString>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <vector>

struct slider_descriptor
{
    int Min;
    int Max;
    int Step;
    int Initial;
    QString Label;
};

using row_descriptor = std::vector<slider_descriptor>;

struct tab_descriptor
{
    QString Label;
    std::vector<row_descriptor> Rows;
};

class slider_panel : public QWidget
{
public:
    static constexpr int DefaultTabIndex = 0;
    static constexpr int BasePanelWidth = 320;

    explicit slider_panel(const std::vector<tab_descriptor> &Tabs, QWidget *Parent = nullptr)
        : QWidget(Parent)
    {
        setAttribute(Qt::WA_TranslucentBackground, true);
        setStyleSheet(
            "QTabWidget { background-color: rgba(20, 20, 20, 140); }"
            "QTabWidget::pane { border: 1px solid rgba(255, 255, 255, 60); background: rgba(0, 0, 0, 125); }"
            "QTabBar { background-color: rgba(20, 20, 20, 140); }"
            "QTabBar::tab { background: rgba(40, 40, 40, 160); color: white; padding: 4px 10px; }"
            "QTabBar::tab:selected { background: rgba(80, 80, 80, 200); }"
            "QLabel { color: white; }"
        );

        // Separate full-width tab bar.
        TabBar_ = new QTabBar(this);
        TabBar_->addTab("main");
        connect(TabBar_, &QTabBar::currentChanged, this, [this](int Index) {
            Pages_->setCurrentIndex(Index);
            FitCurrentTab();
        });

        // Tab contents; its own tab bar is hidden since TabBar_ drives it.
        Pages_ = new QTabWidget(this);
        Pages_->tabBar()->hide();

        // Default empty tab.
        Pages_->addTab(new QWidget(Pages_), "main");
        Sliders_.emplace_back();

        for (const auto &Tab : Tabs)
        {
            auto *Page = new QWidget(Pages_);
            auto *PageLayout = new QVBoxLayout(Page);
            PageLayout->setContentsMargins(8, 8, 8, 8);
            PageLayout->setSpacing(8);

            std::vector<std::vector<QSlider *>> Rows;

            for (const auto &Row : Tab.Rows)
            {
                auto *RowLayout = new QHBoxLayout();
                RowLayout->setSpacing(8);

                std::vector<QSlider *> RowSliders;

                for (const auto &Desc : Row)
                {
                    auto *CellLayout = new QVBoxLayout();
                    CellLayout->setSpacing(2);

                    auto *Label = new QLabel(Desc.Label, Page);
                    Label->setAlignment(Qt::AlignCenter);
                    CellLayout->addWidget(Label);

                    auto *Slider = new QSlider(Qt::Horizontal, Page);
                    Slider->setRange(Desc.Min, Desc.Max);
                    Slider->setSingleStep(std::max(1, Desc.Step));
                    Slider->setPageStep(std::max(1, Desc.Step));
                    Slider->setValue(Desc.Initial);
                    Slider->setMinimumWidth(80);
                    Slider->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
                    CellLayout->addWidget(Slider);

                    auto *ValueLabel = new QLabel(QString::number(Slider->value()), Page);
                    ValueLabel->setAlignment(Qt::AlignCenter);
                    CellLayout->addWidget(ValueLabel);
                    connect(Slider, &QSlider::valueChanged, ValueLabel, [ValueLabel](int Value) {
                        ValueLabel->setText(QString::number(Value));
                    });

                    RowLayout->addLayout(CellLayout, 1);
                    RowSliders.push_back(Slider);
                }

                PageLayout->addLayout(RowLayout);
                Rows.push_back(std::move(RowSliders));
            }

            PageLayout->addStretch(1);

            TabBar_->addTab(Tab.Label);
            Pages_->addTab(Page, Tab.Label);
            Sliders_.push_back(std::move(Rows));
        }

        FullWidth_ = Parent ? Parent->width() : BasePanelWidth;
        FitCurrentTab();
    }

    int Value(int Tab, int Row, int Slider) const
    {
        return Sliders_.at(Tab).at(Row).at(Slider)->value();
    }

    // Call when the window width changes so the tab bar spans the full window.
    void SetFullWidth(int Width)
    {
        if (FullWidth_ == Width)
            return;
        FullWidth_ = Width;
        FitCurrentTab();
    }

private:
    void FitCurrentTab()
    {
        const QWidget *Page = Pages_->currentWidget();
        int PageHeight = 0;
        if (Page) {
            const QSize Hint = Page->sizeHint();
            if (Hint.isValid())
                PageHeight = std::max(0, Hint.height());
        }

        int MaxSlidersPerRow = 0;
        const int TabIndex = TabBar_->currentIndex();
        if (TabIndex >= 0 && TabIndex < static_cast<int>(Sliders_.size()))
        {
            for (const auto &Row : Sliders_[TabIndex])
                MaxSlidersPerRow = std::max(MaxSlidersPerRow, static_cast<int>(Row.size()));
        }

        int Width = BasePanelWidth;
        for (int Count = 3, Extra = 160; Count <= MaxSlidersPerRow; ++Count, Extra /= 2)
            Width += Extra;

        const int TabHeight = TabBar_->sizeHint().height();
        const int TotalHeight = TabHeight + PageHeight;

        TabBar_->setGeometry(0, 0, FullWidth_, TabHeight);
        Pages_->setGeometry(0, TabHeight, Width, PageHeight);
        resize(FullWidth_, TotalHeight);

        // Let mouse events pass through the transparent area to the right of the panel.
        setMask(QRegion(0, 0, FullWidth_, TabHeight) | QRegion(0, TabHeight, Width, PageHeight));
    }

    QTabBar *TabBar_ {};
    QTabWidget *Pages_ {};
    int FullWidth_ {};
    std::vector<std::vector<std::vector<QSlider *>>> Sliders_;
};
