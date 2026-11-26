"""Export the editable report with the installed PySide6 PDF backend."""

import os
from pathlib import Path

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")

from PySide6.QtCore import QMarginsF, QSizeF
from PySide6.QtGui import QFont, QPageLayout, QPageSize, QTextDocument, QTextLength, QTextTable
from PySide6.QtPrintSupport import QPrinter
from PySide6.QtWidgets import QApplication


def main():
    root = Path(__file__).resolve().parents[1]
    output = root.parent / "Lab2_Release" / "24120041_24120043_24120506_Report.pdf"
    output.parent.mkdir(exist_ok=True)
    app = QApplication([])
    printer = QPrinter()
    printer.setResolution(96)
    printer.setOutputFormat(QPrinter.PdfFormat)
    printer.setOutputFileName(str(output))
    printer.setDocName("Báo cáo Đồ án 2 - Quản lý bộ nhớ")
    printer.setPageSize(QPageSize(QPageSize.A4))
    printer.setPageMargins(QMarginsF(18, 17, 18, 17), QPageLayout.Millimeter)
    document = QTextDocument()
    document.setDocumentMargin(0)
    document.setDefaultFont(QFont("Noto Sans", 10))
    document.setPageSize(QSizeF(printer.pageRect(QPrinter.DevicePixel).size()))
    document.setHtml((root / "docs/lab2-report.html").read_text())
    tables = [frame for frame in document.rootFrame().childFrames() if isinstance(frame, QTextTable)]
    assert len(tables) == 3
    for table, widths in zip(tables, ((31, 54, 15), (32, 14, 54), (20, 80))):
        style = table.format()
        style.setCellPadding(4)
        style.setCellSpacing(0)
        style.setColumnWidthConstraints([QTextLength(QTextLength.PercentageLength, width)
                                        for width in widths])
        table.setFormat(style)
    assert document.pageCount() == 4, document.pageCount()
    document.print_(printer)
    assert output.read_bytes().startswith(b"%PDF")
    print(output)
    app.quit()


if __name__ == "__main__":
    main()
