#ifndef SLACKCLIENTCONFIG_H
#define SLACKCLIENTCONFIG_H

#include <QObject>
#include <QSettings>

class SlackClientConfig : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString accessToken READ getAccessToken WRITE setAccessToken NOTIFY accessTokenChanged)
    Q_PROPERTY(QString userId READ getUserId WRITE setUserId NOTIFY userIdChanged)
    Q_PROPERTY(QString teamId READ getTeamId WRITE setTeamId NOTIFY teamIdChanged)
    Q_PROPERTY(QString teamName READ getTeamName WRITE setTeamName NOTIFY teamNameChanged)
    Q_PROPERTY(bool notifyAllMessages READ getNotifyAllMessages WRITE setNotifyAllMessages NOTIFY notifyAllMessagesChanged)
public:
    explicit SlackClientConfig(const QString &team, QObject *parent = 0);

    static QString lastToken();

    void clear();

    QString getAccessToken() const;
    void setAccessToken(QString accessToken);

    QString getUserId() const;
    void setUserId(QString userId);

    QString getTeamId() const;
    void setTeamId(const QString &teamId);

    QString getTeamName() const;
    void setTeamName(const QString &teamName);

    // false: only direct messages and mentions
    bool getNotifyAllMessages() const;
    void setNotifyAllMessages(bool notifyAllMessages);

    static void clearWebViewCache();

signals:
    void accessTokenChanged(const QString &token);
    void userIdChanged(const QString &userId);
    void teamIdChanged(const QString &teamId);
    void teamNameChanged(const QString &teamName);
    void notifyAllMessagesChanged(bool notifyAllMessages);

private:
    QSettings settings;
    QString accessToken;
    QString userId;
    QString teamId;
    QString teamName;
    bool notifyAllMessages;
};

#endif // SLACKCLIENTCONFIG_H
