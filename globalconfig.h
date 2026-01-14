#pragma once

#include <QObject>
#include <QMutexLocker>
#include "yaml-cpp/yaml.h"

// using namespace YAML;

class GlobalConfig : public QObject
{
    Q_OBJECT
public:
    GlobalConfig(const QString& yaml);
    YAML::Node operator[](const char *key);
    // template <typename Key>
    // YAML::Node operator[](const Key& key);
    // YAML::Node operator[](const YAML::Node& key);

    static void setupInst(const QString& yaml);
    static GlobalConfig& getInst();

    GlobalConfig(const GlobalConfig&) = delete;
    GlobalConfig(GlobalConfig&&) = delete;
    YAML::Node node;
private:
    // YAML::Node node;
    QRecursiveMutex mutex;
    static GlobalConfig *_inst;
};