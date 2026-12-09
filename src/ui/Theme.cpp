#include "ytdownloader/ui/Theme.h"

#include <QString>

namespace ytd::Theme {

QString applicationStyleSheet()
{
    return QStringLiteral(R"(
        QMainWindow {
            background-color: #f0f0f0;
        }
        QDialog {
            background-color: #f2f2f2;
        }
        QGroupBox {
            border: 1px solid #c9c9c9;
            margin-top: 9px;
            padding-top: 7px;
            background: transparent;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            subcontrol-position: top left;
            left: 8px;
            padding: 0 3px;
            color: #303030;
        }
        QToolBar {
            background: #f5f5f5;
            border: 0;
            border-bottom: 1px solid #d2d2d2;
            padding: 2px;
            spacing: 1px;
        }
        QToolBar QToolButton {
            border: 1px solid transparent;
            border-radius: 2px;
            padding: 2px 8px;
            margin: 1px;
        }
        QToolBar QToolButton:hover {
            background: #e9e9e9;
            border-color: #c8c8c8;
        }
        QToolBar QToolButton:pressed {
            background: #dedede;
        }
        QToolBar QToolButton:disabled {
            color: #a0a0a0;
        }
        QTableView {
            background: #ffffff;
            alternate-background-color: #f7f7f7;
            selection-background-color: #d3e1ec;
            selection-color: #1f1f1f;
            border: 1px solid #c6c6c6;
            gridline-color: #e3e3e3;
        }
        QHeaderView::section {
            background-color: #ececec;
            color: #303030;
            padding: 4px 6px;
            border: none;
            border-right: 1px solid #d5d5d5;
            border-bottom: 1px solid #c8c8c8;
        }
        QHeaderView::section:hover {
            background-color: #e4e4e4;
        }
        QFrame#bottomPanel {
            background: #f5f5f5;
            border-top: 1px solid #d0d0d0;
        }
        QLabel#metricLabel {
            color: #343b40;
        }
        QLabel#metricValue {
            color: #1f2529;
            font-weight: 600;
        }
    )");
}

} // namespace ytd::Theme
