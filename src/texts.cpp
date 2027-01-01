#include "texts.h"
#include <QFile>
#include <QJsonDocument>
#include <QLocale>

Texts::Texts(QObject *parent) : QObject(parent)
{
    QFile file(":/i18n/texts.json");
    if (file.open(QIODevice::ReadOnly))
        m_texts = QJsonDocument::fromJson(file.readAll()).object();
    QFile shell(":/i18n/shell.json");
    if (shell.open(QIODevice::ReadOnly))
        m_shell = QJsonDocument::fromJson(shell.readAll()).object();
    QStringList wanted = QLocale::system().uiLanguages();
    if (const QString other = qEnvironmentVariable("LIFTOFF_LANGUAGE"); !other.isEmpty())
        wanted.prepend(other);
    const QJsonObject known = m_texts["simple"].toObject();
    m_language = "en";
    for (const QString &language : std::as_const(wanted))
        if (const QString code = language.section('-', 0, 0).section('_', 0, 0); known.contains(code)) {
            m_language = code;
            break;
        }
    QFile keys(":/assets/keyboards.tsv");
    if (keys.open(QIODevice::ReadOnly))
        for (const QByteArray &line : keys.readAll().split('\n'))
            if (const auto parts = line.split('\t'); parts.size() == 2)
                m_keyboards.append(QVariantMap{{"value", QString::fromUtf8(parts[0])}, {"text", QString::fromUtf8(parts[1])}});
}

QString Texts::t(const QString &key, const QVariant &argument) const
{
    const QJsonObject all = m_texts[key].toObject();
    QString text = all[m_language].toString();
    if (text.isEmpty())
        text = all["en"].toString(key);
    return argument.isValid() ? text.replace("%1", argument.toString()) : text;
}

int Texts::shell(const QString &locale) const
{
    const QString language = locale.section('_', 0, 0);
    return language == "en" ? 100 : m_shell[m_shell.contains(locale) ? locale : language].toInt();  // as Dux Shell looks for it
}

QString Texts::keyboard(const QString &layout, const QString &variant) const
{
    const QString wanted = layout + '+' + variant;
    for (const QVariant &k : m_keyboards)
        if (k.toMap()["value"] == wanted)
            return k.toMap()["text"].toString();
    return layout.toUpper();
}
