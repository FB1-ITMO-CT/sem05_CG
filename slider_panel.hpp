#pragma once

#include <QHBoxLayout>
#include <QLabel>
#include <QSizePolicy>
#include <QSlider>
#include <QString>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>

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

class slider_panel : public QTabWidget
{
public:
    static constexpr int DefaultTabIndex = 0;
    static constexpr int PanelWidth = 420;

    explicit slider_panel(const std::vector<tab_descriptor> &Tabs, QWidget *Parent = nullptr)
        : QTabWidget(Parent)
    {
        setAttribute(Qt::WA_StyledBackground, true);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        setStyleSheet(
            "QTabWidget { background-color: rgba(20, 20, 20, 140); }"
            "QTabWidget::pane { border: 1px solid rgba(255, 255, 255, 60); background: transparent; }"
            "QTabBar::tab { background: rgba(40, 40, 40, 160); color: white; padding: 4px 10px; }"
            "QTabBar::tab:selected { background: rgba(80, 80, 80, 200); }"
            "QLabel { color: white; }"
        );

        // Default empty tab.
        addTab(new QWidget(this), "main");
        Sliders_.emplace_back();

        for (const auto &Tab : Tabs)
        {
            auto *Page = new QWidget(this);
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

                    RowLayout->addLayout(CellLayout, 1);
                    RowSliders.push_back(Slider);
                }

                PageLayout->addLayout(RowLayout);
                Rows.push_back(std::move(RowSliders));
            }

            PageLayout->addStretch(1);

            addTab(Page, Tab.Label);
            Sliders_.push_back(std::move(Rows));
        }

        connect(this, &QTabWidget::currentChanged, this, [this](int) { FitCurrentTab(); });
        FitCurrentTab();
    }

    int Value(int Tab, int Row, int Slider) const
    {
        return Sliders_.at(Tab).at(Row).at(Slider)->value();
    }

private:
    void FitCurrentTab()
    {
        const QWidget *Page = currentWidget();
        int PageHeight = 0;
        if (Page) {
            const QSize Hint = Page->sizeHint();
            if (Hint.isValid())
                PageHeight = std::max(0, Hint.height());
        }

        const int Height = tabBar()->sizeHint().height() + PageHeight + 2;
        resize(PanelWidth, Height);
    }

    std::vector<std::vector<std::vector<QSlider *>>> Sliders_;
};
