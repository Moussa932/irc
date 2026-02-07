#include "Client.hpp"
#include "Channel.hpp"
#include <algorithm>

Client::Client() : _fd(-1), _nickname(""), _username(""), _realname(""), _ip(""), _buffer(""), _recvBuffer(""),
                   _auth(false), _registered(false), _pass(false)
{

}

Client::Client(int fd, std::string ip) : _fd(fd),  _nickname(""), _username(""), _realname(""), _ip(ip),  _buffer(""),  _recvBuffer(""),
                                         _auth(false), _registered(false),  _pass(false)
{ 

}

Client::Client(const Client &other) : _fd(other._fd), _nickname(other._nickname), _username(other._username), _realname(other._realname), _ip(other._ip), 
                                      _buffer(other._buffer), _recvBuffer(other._recvBuffer), _auth(other._auth), _registered(other._registered), _pass(other._pass)
{

}

Client & Client::operator=(const Client &iencli)
{
    if (this != &iencli)
    {
        _fd = iencli._fd;
        _nickname = iencli._nickname;
        _username = iencli._username;
        _realname = iencli._realname;
        _ip = iencli._ip;
        _buffer = iencli._buffer;
        _recvBuffer = iencli._recvBuffer;
        _auth = iencli._auth;
        _registered = iencli._registered;
        _pass = iencli._pass;
    }
    return *this;
}

Client::~Client()
{
    _channelsJoin.clear();
}

void Client::addChannelJoin(Channel *channel)
{
    if (channel == NULL)
        return;
    for (size_t i = 0; i < _channelsJoin.size(); i++)
    {
        if (_channelsJoin[i] == channel)
            return;
    }
    _channelsJoin.push_back(channel);
}

void Client::suppChannelJoin(Channel *channel)
{
    if (channel == NULL)
        return;
    std::vector<Channel*>::iterator it = std::find(_channelsJoin.begin(), _channelsJoin.end(), channel);
    if (it != _channelsJoin.end())
        _channelsJoin.erase(it);
}

int Client::getFd() const
{
    return _fd;
}

std::string Client::getNickname() const
{
    return _nickname;
}

std::string Client::getUsername() const
{
    return _username;
}

std::string Client::getIp() const
{
    return _ip;
}

std::string &Client::getBuffer()
{
    return _buffer;
}

std::string &Client::getRcvBuffer()
{
    return _recvBuffer;
}

std::vector<Channel*> &Client::getChannelJoin()
{
    return _channelsJoin;
}

bool Client::getAuth() const
{
    return _auth;
}

bool Client::getReg() const
{
    return _registered;
}

bool Client::getPass() const
{
    return _pass;
}

void Client::setNickname(std::string n)
{
    _nickname = n;
}

void Client::setUsername(std::string u)
{
    _username = u;
}

void Client::setRealName(std::string r)
{
    _realname = r;
}

void Client::setAuth(bool b)
{
    _auth = b;
}

void Client::setReg(bool b)
{
    _registered = b;
}

void Client::setPass(bool b)
{
    _pass = b;
}

void Client::addBuffer(std::string s)
{
    _buffer += s;
}

void Client::clearBuffer()
{
    _buffer.clear();
}

void Client::removeBuffer(size_t len)
{
    if (len >= _buffer.length())
        _buffer.clear();
    else
        _buffer.erase(0, len);
}


