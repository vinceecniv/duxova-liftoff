// What this computer knows: the answers it can give, and facts that tell whether Duxova runs on it.
#pragma once
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QVariantList>
#include <functional>

namespace Computer {
// { answers: as in the answer file, files: {picture, wallpaper}, facts: {...} }
// Passwords of networks are not in it: see wifiPassword().
QJsonObject look();
// The printers, as printers() below makes them. Apart from the rest, because the network can take some seconds.
QJsonArray printersHere();
// The system asks for permission here, when it wants to.
QString wifiPassword(const QString &name);
// The key for the boot menu of this make, empty when unknown.
QString bootKey(const QString &vendor, const QString &product);
QVariantList bootKeys();  // of the common makes: [{name, kind, keys}]

// A network from its profile in Windows: name, hidden, security and password; `locked` when only an administrator may read that.
// Empty for a company or a school, with an account of its own: no password that we can pass on.
QJsonObject network(const QByteArray &xml);
QString queueName(const QString &name);  // the name that CUPS makes of a printer

// A printer as somebody set it up here, and one that makes itself known on the network or on a USB port.
struct Queue { QString name, info, uri; bool account = false, main = false; };
struct Service { QString name, type, host, address; int port = 631; bool here = false; QHash<QString, QString> about; };
enum class Reply { Ready, Driver, Account, Nothing };  // what a printer says when it is asked for the formats that it takes
// [{name, state, uri, default, take}]. state: ready, try (off now), unplugged, driver or account; the last two do not come along.
// `ask` gets a host, a port and a path; `usb` gives the state of one on USB.
QJsonArray printers(const QList<Queue> &queues, const QList<Service> &services, const std::function<Reply(const QString &, int, const QString &)> &ask, const std::function<QString(const QString &)> &usb);
QList<Service> services(const QByteArray &browsed);  // of `avahi-browse -rpt`
Reply askPrinter(const QString &host, int port, const QString &path);
// One screen from its EDID: id, serial and its own size.
QJsonObject edid(const QByteArray &data);
}
