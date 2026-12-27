#include "MainWindow.h"

#include <QMessageBox>
#include <QStatusBar>

#include "ViewportWidget.h"

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle(tr("Foundry Editor"));

    m_viewport = new ViewportWidget(this);
    setCentralWidget(m_viewport);

    statusBar()->showMessage(tr("WASD move  |  Space jump  |  Left-drag orbit camera  |  T toggle debug draw"));

    // Queued: the failure is reported from inside the GL init, and we don't
    // want to open a modal dialog in the middle of Qt's paint cycle.
    connect(m_viewport, &ViewportWidget::initializationFailed,
            this, &MainWindow::OnViewportInitializationFailed, Qt::QueuedConnection);

    m_viewport->setFocus();
}

void MainWindow::OnViewportInitializationFailed(const QString& reason)
{
    QMessageBox::critical(this, tr("Foundry Editor"),
                          tr("The viewport could not be initialized:\n\n%1").arg(reason));
}