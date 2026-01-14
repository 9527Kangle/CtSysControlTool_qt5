#ifndef CONFIGURATION_H
#define CONFIGURATION_H

#include <QWidget>
#include "halconfig.h"

class Configuration : public HalConfig
{
    Q_OBJECT
public:
    explicit Configuration(QWidget *parent = nullptr);

signals:
};

#endif // CONFIGURATION_H
