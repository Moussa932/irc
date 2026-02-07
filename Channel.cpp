#include "Channel.hpp"
#include <ctime>
#include <algorithm>
#include <sys/socket.h>


Channel::Channel() : _name(""), _key(""), _topic(""), _topicSetter(""), _topicTime(0), _inviteOnly(false),
                    _topicRestrict(false), _hasKey(false), _hasLimit(false), _limitUser(0)
{

}

Channel::Channel(std::string name) : _name(name), _key(""), _topic(""), _topicSetter(""), _topicTime(0), _inviteOnly(false),
                                     _topicRestrict(false), _hasKey(false), _hasLimit(false), _limitUser(0)
{

}

Channel::Channel(const Channel &other) : _name(other._name), _key(other._key), _topic(other._topic), _topicSetter(other._topicSetter), 
                                         _topicTime(other._topicTime), _inviteOnly(other._inviteOnly), _topicRestrict(other._topicRestrict), 
                                         _hasKey(other._hasKey), _hasLimit(other._hasLimit), _limitUser(other._limitUser)
{

}

Channel & Channel::operator=(const Channel &chan)
{
    if (this != &chan)
    {
        _name = chan._name;
        _key = chan._key;
        _topic = chan._topic;
        _topicSetter = chan._topicSetter;
        _topicTime = chan._topicTime;
        _inviteOnly = chan._inviteOnly;
        _topicRestrict = chan._topicRestrict;
        _hasKey = chan._hasKey;
        _hasLimit = chan._hasLimit;
        _limitUser = chan._limitUser;
    }
    return *this;
}

Channel::~Channel()
{
    _members.clear();
    _operators.clear();
    _invited.clear();
}

std::string Channel::getName() const
{
    return _name;
}

std::string Channel::getKey() const
{
    return _key;
}

std::string Channel::getTopic() const
{
    return _topic;
}

time_t Channel::getTopicTime() const
{
    return _topicTime;
}

std::string Channel::getTopicSetter() const
{
    return _topicSetter;
}

bool Channel::getModeInvite() const
{
    return _inviteOnly;
}

std::string Channel::getMode() const
{
    std::string mode = "+";
    if (_inviteOnly)
        mode += "i";
    if (_topicRestrict)
        mode += "t";
    if (_hasKey)
        mode += "k";
    if (_hasLimit)
        mode += "l";
    if (mode == "+")
        return "";
    return mode;
}

bool Channel::getModeTopic() const
{
    return _topicRestrict;
}

bool Channel::getTopicRestrict() const
{
    return _topicRestrict;
}

bool Channel::getModeKey() const
{
    return _hasKey;
}

int Channel::getLimit() const
{
    if (_hasLimit)
        return _limitUser;
    return 0;
}

size_t Channel::getUserCount()
{
    return _members.size();
}

std::vector<Client*> Channel::getMembers()
{
    return _members;
}

std::vector<Client*> Channel::getOperators()
{
    return _operators;
}

std::vector<std::string> Channel::getInvited()
{
    return _invited;
}

// Mode setters
void Channel::setModeInvite(bool val)
{
    _inviteOnly = val;
}

void Channel::setModeTopic(bool val)
{
    _topicRestrict = val;
}

void Channel::setTopicRestrict(bool val)
{
    _topicRestrict = val;
}

void Channel::setModeKey(bool val, std::string key)
{
    _hasKey = val;
    if (val)
        _key = key;
    else
        _key = "";
}

void Channel::setLimit(bool val, int limit)
{
    _hasLimit = val;
    if (val && limit > 0)
        _limitUser = limit;
    else
        _limitUser = 0;
}

void Channel::setTopic(std::string t)
{
    _topic = t;
}

void Channel::setTopicTime(time_t t)
{
    _topicTime = t;
}

void Channel::setTopicSetter(std::string t)
{
    _topicSetter = t;
}

void Channel::setMembers(std::vector<Client*> members)
{
    _members = members;
}

void Channel::setOperators(std::vector<Client*> operators)
{
    _operators = operators;
}

void Channel::setInvited(std::vector<std::string> invited)
{
    _invited = invited;
}

void Channel::addMember(Client *client)
{
    if (client == NULL)
        return;
    for (size_t i = 0; i < _members.size(); i++)
    {
        if (_members[i] == client)
            return;
    }
    _members.push_back(client);
}

void Channel::removeMember(Client *client)
{
    std::vector<Client*>::iterator itOp = std::find(_operators.begin(), _operators.end(), client);
    if (itOp != _operators.end())
        _operators.erase(itOp);
    std::vector<Client*>::iterator itMem = std::find(_members.begin(), _members.end(), client);
    if (itMem != _members.end())
        _members.erase(itMem);
    if (!_members.empty() && _operators.empty())
    {
        Client* newAdmin = _members[0];
        _operators.push_back(newAdmin);
        std::string msg = ":Server MODE " + _name + " +o " + newAdmin->getNickname() + "\r\n";
        broadcast(msg, -1); 
        std::cout << "[INFO] " << newAdmin->getNickname() << " est devenu le nouvel operateur de " << _name << std::endl;
    }
}

bool Channel::isMember(Client *client)
{
    if (client == NULL)
        return false;
    for (size_t i = 0; i < _members.size(); i++)
    {
        if (_members[i] == client)
            return true;
    }
    return false;
}

void Channel::addOperator(Client *c)
{
    if (c == NULL)
        return;
    for (size_t i = 0; i < _operators.size(); i++)
    {
        if (_operators[i] == c)
            return;
    }
    _operators.push_back(c);
}

bool Channel::isOperator(Client *client)
{
    if (client == NULL)
        return false;
    for (size_t i = 0; i < _operators.size(); i++)
    {
        if (_operators[i] == client)
            return true;
    }
    return false;
}

void Channel::removeOperator(Client *c)
{
    if (c == NULL)
        return;
    std::vector<Client*>::iterator it = std::find(_operators.begin(), _operators.end(), c);
    if (it != _operators.end())
        _operators.erase(it);
}

void Channel::addInvited(std::string nickname)
{
    if (nickname.empty())
        return;
    for (size_t i = 0; i < _invited.size(); i++)
    {
        if (_invited[i] == nickname)
            return;
    }
    _invited.push_back(nickname);
}

void Channel::removeInvited(std::string nickname)
{
    std::vector<std::string>::iterator it = std::find(_invited.begin(), _invited.end(), nickname);
    if (it != _invited.end())
        _invited.erase(it);
}

bool Channel::isInvited(std::string nickname)
{
    for (size_t i = 0; i < _invited.size(); i++)
    {
        if (_invited[i] == nickname)
            return true;
    }
    return false;
}

void Channel::broadcast(std::string msg, int excludeFd)
{
    for (size_t i = 0; i < _members.size(); i++)
    {
        if (_members[i]->getFd() != excludeFd)
        {
            std::string toSend = msg;
            if (toSend.length() < 2 || toSend.substr(toSend.length() - 2) != "\r\n")
                toSend += "\r\n";
            _members[i]->addBuffer(toSend);
        }
    }
}

std::string Channel::getUserList()
{
    std::string list;
    for (size_t i = 0; i < _members.size(); i++)
    {
        if (i > 0)
            list += " ";
        if (isOperator(_members[i]))
            list += "@";
        list += _members[i]->getNickname();
    }
    return list;
}