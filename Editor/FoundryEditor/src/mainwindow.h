#pragma once

#include <QMainWindow>

class ViewportWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void OnViewportInitializationFailed(const QString& reason);

private:
    ViewportWidget* m_viewport = nullptr;
};