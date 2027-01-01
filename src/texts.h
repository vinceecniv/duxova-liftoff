// Every text, from i18n/texts.json: { key: { language: text } }. %1 takes the argument.
#pragma once
#include <QJsonObject>
#include <QObject>
#include <QVariantList>

class Texts : public QObject
{
    Q_OBJECT
public:
    explicit Texts(QObject *parent = nullptr);
    Q_INVOKABLE QString t(const QString &key, const QVariant &argument = {}) const;
    Q_INVOKABLE QVariantList keyboards() const { return m_keyboards; }
    Q_INVOKABLE QString keyboard(const QString &layout, const QString &variant) const;

private:
    QJsonObject m_texts;
    QString m_language;
    QVariantList m_keyboards;
};
