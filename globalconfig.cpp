#include "globalconfig.h"

GlobalConfig *GlobalConfig::_inst = nullptr;

void GlobalConfig::setupInst(const QString& yaml)
{
    _inst = new GlobalConfig(yaml);
}

GlobalConfig& GlobalConfig::getInst()
{
    return *_inst;
}

GlobalConfig::GlobalConfig(const QString& yaml) : 
    node(YAML::LoadFile(yaml.toStdString().c_str()))
{

}

YAML::Node GlobalConfig::operator[](const char *key)
{
    QMutexLocker locker(&mutex);
    return node[key];
}

// template <typename Key>
// YAML::Node GlobalConfig::operator[](const Key& key)
// {
//     QMutexLocker locker(&mutex);
//     return node[key];
// }

// YAML::Node GlobalConfig::operator[](const YAML::Node& key)
// {
//     QMutexLocker locker(&mutex);
//     return node[key];
// }