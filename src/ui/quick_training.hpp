#pragma once
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSaveFile>

namespace patchy::ui {
inline QString quickTrainingFile(){
  return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("quick-fields.json");
}
inline QJsonObject importQuickTraining(const QJsonObject& src){
  const auto fail=[](QString message){return QJsonObject{{"error",message}};};
  if(src.contains("format") && src["format"]!="glyphdesk-training-v1")return fail("不支持的训练库格式");
  auto incoming=src.contains("format")?src["profiles"].toObject():src;
  if(incoming.isEmpty())return fail("训练库为空");
  const auto path=quickTrainingFile();
  QJsonObject table;
  QFile prior(path);
  if(prior.exists()){
    if(!prior.open(QIODevice::ReadOnly))return fail(prior.errorString());
    auto parsed=QJsonDocument::fromJson(prior.readAll());
    if(!parsed.isObject())return fail("已有训练库无法读取");
    table=parsed.object();
    prior.close();
  }
  int count=0;
  static const QRegularExpression fingerprint("^[a-fA-F0-9]{64}$");
  for(auto it=incoming.constBegin();it!=incoming.constEnd();++it){
    if(!fingerprint.match(it.key()).hasMatch())return fail("样本标识无效");
    auto fields=it.value().isArray()?it.value().toArray():it.value().toObject()["fields"].toArray();
    if(fields.isEmpty())return fail("样本缺少字段");
    QJsonArray filtered;
    for(const auto& entry:fields){
      auto f=entry.toObject();
      QJsonObject row;
      for(auto k:{"x","y","w","h"}){
        if(!f[k].isDouble()||f[k].toDouble()<0||f[k].toDouble()>1000000)return fail("字段坐标无效");
        row[k]=f[k];
      }
      if(f["w"].toDouble()<=0||f["h"].toDouble()<=0)return fail("字段尺寸无效");
      for(auto k:{"font","color","bg"})if(f[k].isString())row[k]=f[k];
      const auto align=f["defaultAlign"].toString(f["textAlign"].toString());
      if(!align.isEmpty()){
        if(align!="left"&&align!="center"&&align!="right")return fail("对齐方式无效");
        row["defaultAlign"]=align;
      }
      filtered.append(row);
      ++count;
    }
    table[it.key().toLower()]=filtered;
  }
  const auto bytes=QJsonDocument(table).toJson(QJsonDocument::Compact);
  if(bytes.size()>16*1024*1024)return fail("训练库超过 16 MB");
  QDir().mkpath(QFileInfo(path).absolutePath());
  QSaveFile out(path);
  if(!out.open(QIODevice::WriteOnly)||out.write(bytes)!=bytes.size()||!out.commit())return fail(out.errorString());
  return {{"profiles",int(incoming.size())},{"fields",count},{"total",int(table.size())}};
}
}
