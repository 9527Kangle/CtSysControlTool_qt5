#pragma once

#include <QObject>
#include <QFont>

class QPushButton;
class QLabel;

class IconHelper : public QObject
{
public:
    static void setIcon(QPushButton *w, QChar code, uint dwSize); 
    static void setIcon(QLabel *w, QChar code, uint dwSize); 

private:
    static IconHelper *_inst;
    QFont iconFont;
    IconHelper();
    IconHelper(const IconHelper&) = delete;
    IconHelper(IconHelper&&) = delete;
    static IconHelper *_getInst();

};