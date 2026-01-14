#include "iconhelper.h"
#include <QFontDatabase>
#include <QPushButton>
#include <QLabel>
#include <QVariant>

IconHelper *IconHelper::_inst = nullptr;

IconHelper::IconHelper()
{
    int id = QFontDatabase::addApplicationFont(":/res/font/icon.ttf");
    QStringList fontNames = QFontDatabase::applicationFontFamilies(id);
    iconFont = QFont(fontNames.at(0));
    // 抗锯齿
    iconFont.setStyleStrategy(QFont::StyleStrategy::PreferAntialias);
}

IconHelper *IconHelper::_getInst()
{
    if (!_inst)
    {
        _inst = new IconHelper;
    }
    return _inst;
}

void IconHelper::setIcon(QPushButton *w, QChar code, uint dwSize)
{
    _getInst()->iconFont.setPixelSize(dwSize);

    w->setFont(_getInst()->iconFont);
    w->setText(code);
    w->setProperty("class", QVariant("IconfontBtn"));
} 

void IconHelper::setIcon(QLabel *w, QChar code, uint dwSize)
{
    _getInst()->iconFont.setPixelSize(dwSize);

    w->setFont(_getInst()->iconFont);
    w->setText(code);
    w->setAlignment(Qt::AlignmentFlag::AlignCenter);
}

