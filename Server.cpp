#include "Server.hpp"
#include <cstdio>
#include <iostream>
#include <sstream>
#include <set>

Server::Server() : _port(0), _pass(""), _serveurName("ircserv"), _serverInfo("ft_irc 42")
{

}

Server::Server(const Server &other) : _port(other._port), _serverFd(-1), _pass(other._pass), _serveurName(other._serveurName), _serverInfo(other._serverInfo) 
{

}

Server & Server::operator=(const Server &other) 
{
    if (this != &other) 
    {
        _port = other._port;
        _pass = other._pass;
        _serveurName = other._serveurName;
        _serverInfo = other._serverInfo;
    }
    return *this;
}

Server::Server(int port, const std::string &pass) : _port(port), _pass(pass), _serveurName("ircserv"), _serverInfo("ft_irc 42") 
{
  _serverFd = socket(AF_INET, SOCK_STREAM, 0);
  if (_serverFd < 0)
    throw std::runtime_error("socket() failed");
  int val = 1;
  if (setsockopt(_serverFd, SOL_SOCKET, SO_REUSEADDR, &val, sizeof(val)) < 0)
  {
    close(_serverFd);
    throw std::runtime_error("setsockopt(REUSEADDR) failed");
  }
  struct sockaddr_in server_addr;
  std::memset(&server_addr, 0, sizeof(server_addr));
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
  server_addr.sin_port = htons(_port);
  if (bind(_serverFd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
  {
    close(_serverFd);
    throw std::runtime_error(std::string("bind() failed: ") + std::strerror(errno));
  }
  if (listen(_serverFd, SOMAXCONN) < 0)
  {
    close(_serverFd);
    throw std::runtime_error("listen() failed");
  }
  if (fcntl(_serverFd, F_SETFL, O_NONBLOCK) < 0)
  {
    close(_serverFd);
    throw std::runtime_error("fcntl() failed to set O_NONBLOCK");
  }
  std::cout << "Server initialized on port " << _port << std::endl;
  struct pollfd pfd;
  pfd.fd = _serverFd;
  pfd.events = POLLIN;
  pfd.revents = 0;
  _pollFds.push_back(pfd);
}

Server::~Server()
{
    std::cout << "[INFO] Closing server..." << std::endl;
    for (std::map<int, Client*>::iterator it = _clientsMap.begin(); it != _clientsMap.end(); ++it)
    {
        if (it->first >= 0)
            close(it->first);
        delete it->second;
    }
    _clientsMap.clear();
    for (std::map<std::string, Channel*>::iterator it = _channelsMap.begin(); it != _channelsMap.end(); ++it)
    {
      if (it->second)
        delete it->second;
    }
    _channelsMap.clear();
    if (_serverFd >= 0)
        close(_serverFd);
    _pollFds.clear();
    
    std::cout << "[INFO] Server shut down cleanly." << std::endl;
}

void Server::run() 
{
  int pollCount = poll(&_pollFds[0], _pollFds.size(), 1000);
  if (pollCount <= 0) 
  {
    if (pollCount < 0) 
    {
      if (errno == EINTR)
        return;
      throw std::runtime_error("Fatal error in poll");
    } 
    else if (pollCount == 0)
      return;
  }
  for (size_t i = 0; i < _pollFds.size() && pollCount; i++) 
  {
    if (_pollFds[i].revents == 0)
      continue;
    if (_pollFds[i].revents & (POLLERR | POLLHUP | POLLNVAL))
    {
      if (_pollFds[i].fd == _serverFd)
        throw std::runtime_error("Server socket error");
      clientRemove(_pollFds[i].fd);
      i--;
      pollCount--;
      continue;
    }
    if (_pollFds[i].revents & POLLIN) 
    {
      if (_pollFds[i].fd == _serverFd) 
        newClient();
      else if (!clientActivities(_pollFds[i].fd)) 
        i--;
      pollCount--;
      continue;
    }
    if (_pollFds[i].revents & POLLOUT) 
    {
      Client *client = _clientsMap[_pollFds[i].fd];
      std::string &sendBuf = client->getBuffer();
      if (!sendBuf.empty()) {
        ssize_t sent = send(_pollFds[i].fd, sendBuf.c_str(), sendBuf.length(), 0);
        if (sent > 0)
          sendBuf.erase(0, sent);
        else if (sent == -1)
          if (errno != EWOULDBLOCK && errno != EAGAIN) {
            clientRemove(_pollFds[i].fd);
            i--;
            continue;
          }
      }
      if (sendBuf.empty())
        _pollFds[i].events &= ~POLLOUT;
    }
    pollCount--;
  }
  for (size_t i = 0; i < _pollFds.size(); ++i)
    {
        if (_pollFds[i].fd == _serverFd)
            continue;
        if (_clientsMap.find(_pollFds[i].fd) != _clientsMap.end())
        {
            Client *client = _clientsMap[_pollFds[i].fd];
            if (!client->getBuffer().empty())
                _pollFds[i].events |= POLLOUT;
        }
    }
}

void Server::newClient() 
{
  struct sockaddr_in clientAddr;
  socklen_t clientSize = sizeof(clientAddr);
  int clientFd = accept(_serverFd, (struct sockaddr *)&clientAddr, &clientSize);
  if (clientFd < 0)
    return;
  if (fcntl(clientFd, F_SETFL, O_NONBLOCK) < 0)
  {
    close(clientFd);
    return;
  }
  struct pollfd clientPollFd;
  clientPollFd.fd = clientFd;
  clientPollFd.events = POLLIN;
  clientPollFd.revents = 0;
  _pollFds.push_back(clientPollFd);
  std::string hostname = inet_ntoa(clientAddr.sin_addr);
  Client *newClient = new Client(clientFd, hostname);
  _clientsMap[clientFd] = newClient;
  std::cout << "[INFO] New client connected: fd=" << clientFd << " ip=" << hostname << std::endl;
}

bool Server::clientActivities(int clientFd) 
{
  char buffer[4096];
  std::memset(buffer, 0, 4096);
  ssize_t count = recv(clientFd, buffer, sizeof(buffer) -1, 0);
  if (count <= 0) 
  {
    if (count == 0)
      std::cout << " client fd " << clientFd << " deconnected" << std::endl;
    else if (count == -1) 
    {
      if (errno != EAGAIN && errno != EWOULDBLOCK)
        std::cerr << "Read error for client fd " << clientFd << std::endl;
    }
    clientRemove(clientFd);
    return false;
  }
  _clientsMap[clientFd]->getRcvBuffer().append(buffer, count);
  std::string &bufferTmp = _clientsMap[clientFd]->getRcvBuffer();
  size_t i;
  while ((i = bufferTmp.find('\n')) != std::string::npos) 
  {
    std::string line = bufferTmp.substr(0, i);
    if (!line.empty() && line[line.length() - 1] == '\r')
      line.erase(line.length() - 1);
     bufferTmp.erase(0, i + 1);
    if (!line.empty()) 
    {
      std::cout << "Command : " << line << std::endl;
      if (!executeCmd(clientFd, line))
        return (false);
    }
  }
  return true;
}

void Server::msgToClient(int clientFd, std::string msg) 
{
  if (msg.length() < 2 || msg.substr(msg.length() - 2) != "\r\n")
    msg += "\r\n";
  if (_clientsMap.find(clientFd) != _clientsMap.end())
    _clientsMap[clientFd]->getBuffer() += msg;
}

void Server::clientRemove(int clientFd) 
{
  if (_clientsMap.find(clientFd) == _clientsMap.end())
    return;
  Client *client = _clientsMap[clientFd];
  std::string byeBye = ":" + client->getNickname() + " QUIT :Client disconnected\r\n";
  std::vector<Channel *> listChannel = client->getChannelJoin();
  for (size_t i = 0; i < listChannel.size(); i++) 
  {
    Channel *channel = listChannel[i];
    channel->broadcast(byeBye, clientFd);
    channel->removeMember(client);
    if (channel->getUserCount() == 0) 
    {
      _channelsMap.erase(channel->getName());
      delete channel;
      std::cout << "[INFO] Empty channel deleted." << std::endl;
    }
  }
  close(clientFd);
  for (std::vector<struct pollfd>::iterator it = _pollFds.begin(); it != _pollFds.end(); ++it) 
  {
    if (it->fd == clientFd) 
    {
      _pollFds.erase(it);
      break;
    }
  }
  delete client;
  _clientsMap.erase(clientFd);
  std::cout << "[INFO] Client " << clientFd << " deleted." << std::endl;
}

void Server::serveurMotd(int clientFd) 
{
    Client *client = _clientsMap[clientFd];
    std::string nick = client->getNickname();

    msgToClient(clientFd, ":" + _serveurName + " 375 "+ nick + " :- Server Message of the Day - ");
    msgToClient(clientFd, ":" + _serveurName + " 372 " + nick + " :- ..................................... -");
    msgToClient(clientFd, ":" + _serveurName + " 372 " + nick + " :-   Welcome to our IRC server ! -");
    msgToClient(clientFd, ":" + _serveurName + " 372 " + nick + " :-        Projet ft_irc de 42            -");
    msgToClient(clientFd, ":" + _serveurName + " 372 "  + nick + " :- ..................................... -");
    msgToClient(clientFd, ":" + _serveurName + " 376 " + nick + " :End of /MOTD command.");
}

void Server::clientRegister(int clientFd) 
{
    Client* client = _clientsMap[clientFd];
    client->setReg(true);
    std::string nickname = client->getNickname();
    msgToClient(clientFd, "001 " + nickname + " :Welcome to the IRC server " + nickname);
    msgToClient(clientFd, "002 " + nickname + " :Your host is ... (some host info)");
    msgToClient(clientFd, "003 " + nickname + " :This server was created ...");
    msgToClient(clientFd, ":" + _serveurName + " 004 " + nickname + " " + _serveurName + " 1.0 o itkol");
    serveurMotd(clientFd);
}


std::vector<std::string> Server::parseCmd(std::string line) 
{
  std::vector<std::string> param;
  size_t sepPos = line.find(" :");
  std::string suffixe;
  if (sepPos != std::string::npos) 
  {
    suffixe = line.substr(sepPos + 2);
    line = line.substr(0, sepPos);
  }
  std::stringstream ss(line);
  std::string word;
  while (ss >> word)
    param.push_back(word);
  if (sepPos != std::string::npos)
    param.push_back(suffixe);
  return param;
}

bool Server::executeCmd(int clientFd, std::string line) 
{
  if (line.empty())
    return true;
  std::vector<std::string> param = parseCmd(line);
  if (param.empty())
    return true;
  std::string cmd = param[0];
  for (size_t i = 0; i < cmd.size(); i++)
    cmd[i] = std::toupper(cmd[i]);
  param.erase(param.begin());
  if (cmd == "QUIT")
    return (quitCommand(clientFd, param));
  else if (cmd == "USER")
    userCommand(clientFd, param);
  else if (cmd == "PING")
    pingCommand(clientFd, param);
  else if (cmd == "PASS")
    passCommand(clientFd, param);
  else if (cmd == "KICK")
    kickCommand(clientFd, param);
  else if (cmd == "JOIN")
    joinCommand(clientFd, param);
  else if (cmd == "NICK")
    nickCommand(clientFd, param);
  else if (cmd == "PRIVMSG")
    privmsgCommand(clientFd, param);
  else if (cmd == "PART")
    partCommand(clientFd, param);
  else if (cmd == "INVITE")
    inviteCommand(clientFd, param);
  else if (cmd == "TOPIC")
    topicCommand(clientFd, param);
  else if (cmd == "MODE")
    modeCommand(clientFd, param);
  else
    msgToClient(clientFd, ":" + _serveurName + " 421 " + cmd + " :Unknow command");
  return true;
}

void Server::broadcastToChannel(int clientFd, std::string msg) 
{
    if (_clientsMap.find(clientFd) == _clientsMap.end())
        return;
    Client *client = _clientsMap[clientFd];
    std::vector<Channel *> &listChannel = client->getChannelJoin();
    if (listChannel.empty())
        return;
    std::set <int> destFd;
    destFd.insert(clientFd);
    for (size_t i = 0; i < listChannel.size(); i++) 
    {
        std::vector< Client* > members = listChannel[i]->getMembers();
        for (size_t j = 0; j < members.size(); j++)
            destFd.insert(members[j]->getFd());
    }
    for (std::set<int>::iterator it = destFd.begin(); it != destFd.end(); ++it)
        msgToClient(*it, msg);
}

void Server::passCommand(int clientFd, std::vector<std::string> params) 
{
  Client *client = _clientsMap[clientFd];
  std::string currentNick = client->getNickname().empty() ? "*" : client->getNickname();
  if (params.size() < 1 || params[0].empty()) 
    return (msgToClient(clientFd, ":" + _serveurName + " 461 " + currentNick + " USER :Not enough parameters"));
  if (client->getPass()) 
    return (msgToClient(clientFd, ":" + _serveurName +  "462 " + currentNick + " PASS :Password already set"));
  if (params[0] != _pass) 
    return (msgToClient(clientFd, ":" + _serveurName + " 464 " + currentNick + " PASS :Password incorrect"));
  client->setPass(true);
}

bool Server::isValidNick(const std::string& nickname)
{
  if (nickname.empty()) 
    return false;
    std::string str = "_";
  if (!isalpha(nickname[0]) && str.find(nickname[0]) == std::string::npos)
    return false;
  for (size_t i = 1; i < nickname.size(); ++i) 
  {
    if (!isalnum(nickname[i]) && str.find(nickname[i]) == std::string::npos)
      return false;
  }
  return true;

}

std::string Server::toUpper(const std::string &str)
{
  std::string upperStr = str;
  for (size_t i = 0; i < upperStr.length(); ++i)
    upperStr[i] = std::toupper(static_cast<unsigned char>(upperStr[i]));
  return upperStr;
}

void Server::nickCommand(int clientFd, std::vector<std::string> params)
{
  Client *client = _clientsMap[clientFd];
  std::string currentNick = client->getNickname().empty() ? "*" : client->getNickname();
  if (params.empty() || params[0].empty())
    return msgToClient(clientFd, ":" + _serveurName + " 431 " + currentNick + " :No nickname given");
  if (!client->getPass())
    return (msgToClient(clientFd, ":" + _serveurName + " 464 " + currentNick + " :Password incorrect"));
  std::string nickname = params[0];
  if (!isValidNick(nickname))
    return (msgToClient(clientFd, ":" + _serveurName + " 432 " + currentNick + " " + nickname + " :Erroneous nickname"));
  if (nickname.length() > 9)
    nickname = nickname.substr(0, 9);
  for (std::map<int, Client*>::iterator it = _clientsMap.begin(); it != _clientsMap.end(); ++it)
   {
        Client* other = it->second;
        if (toUpper(other->getNickname()) == toUpper(nickname) && other != client) 
          return (msgToClient(clientFd, ":" + _serveurName + " 433 " + currentNick + " " + nickname + " :Nickname is already in use"));
    }
  if (client->getReg())
  {
    std::string msg = ":" + currentNick + "!" + client->getUsername();
    msg += "@" + client->getIp() + " NICK " + nickname;
    broadcastToChannel(clientFd, msg);
    msgToClient(clientFd, msg);
  }
  client->setNickname(nickname);
  if (!client->getReg() && client->getPass() && !client->getUsername().empty())
    clientRegister(client->getFd());
}

void Server::userCommand(int clientFd, std::vector<std::string> params)
{
  Client *client = _clientsMap[clientFd];
  std::string currentNick = client->getNickname().empty() ? "*" : client->getNickname();
  if (params.size() < 4 )
    return (msgToClient(clientFd, ":" + _serveurName + " 461 " + currentNick + " USER :Not enough parameters"));
  if (!client->getPass())
    return (msgToClient(clientFd, ":" + _serveurName + " 464 " + currentNick + " :Password incorrect"));
  if (client->getReg())
    return (msgToClient(clientFd, ":" + _serveurName + " 462 " + currentNick + " :You may not reregister"));
  client->setUsername(params[0]);
  client->setRealName(params[3]);
  if (!client->getReg() && client->getPass() && !client->getNickname().empty())
    clientRegister(client->getFd());
}

bool Server::quitCommand(int clientFd, std::vector<std::string> params)
{
    std::string defMsg;
    if (params.empty() || params[0].empty())
        defMsg = "Salam";
    else
        defMsg = params[0];
    Client *client = _clientsMap[clientFd];
    std::string quitMsg = ":" + client->getNickname() + client->getUsername();
    quitMsg += "@" + client->getIp() + " QUIT :" + defMsg;
    broadcastToChannel(clientFd, quitMsg);
    clientRemove(clientFd);
    return false;;
}

void Server::pingCommand(int clientFd, std::vector<std::string> params)
{
    if (params.empty() || params[0].empty())
        msgToClient(clientFd, "PONG " + _serveurName + "\r\n");
    else
    {
        msgToClient(clientFd, "PONG " + _serveurName + " :" + params[0]);
    }
}

void Server::privmsgCommand(int clientFd, std::vector<std::string> params)
{
    Client *client = _clientsMap[clientFd];
    if (params.size() < 2)
    {
        if (params.empty() || params[0].empty())
          msgToClient(clientFd, ":" + _serveurName + " 411 " + client->getNickname() + " :No recipient given (PRIVMSG)");
        else 
           msgToClient(clientFd, ":" + _serveurName + " 412 " + client->getNickname() + " :No text to send");
        return ;
    }
    if (!client->getReg())
        return (msgToClient(clientFd, ":" + _serveurName + " 451 " + client->getNickname() + " :You have not registered"));
    std::string target = params[0];
    std::string message = params[1];
    if (target[0] == '#' || target[0] == '&')
    {
        std::map<std::string, Channel*>::iterator it = _channelsMap.find(toUpper(target));
        if (it == _channelsMap.end())
          return (msgToClient(clientFd, ":" + _serveurName + " 403 " + client->getNickname() + " " + target + " :No such channel"));
        Channel *channel = it->second;
        if (channel->isMember(client))
        {
            std::string msg = ":" + client->getNickname() + "!" + client->getUsername() + "@" + client->getIp() + " PRIVMSG " + target + " :" + message + "\r\n";
            channel->broadcast(msg, clientFd);
        }
        else
            msgToClient(clientFd, ":" + _serveurName + " 404 " + client->getNickname() + " " + target + " :Cannot send to channel");
    }
    else
    {
        Client *destClient = getClientNick(target);
        if (destClient == NULL)
          return (msgToClient(clientFd, ":" + _serveurName + " 401 " + client->getNickname() + " " + target + " :No such nick/channel"));
        std::string msg = ":" + client->getNickname() + "!" + client->getUsername() + "@" + client->getIp() + " PRIVMSG " + target + " :" + message + "\r\n";
        msgToClient(destClient->getFd(), msg); 
    }    
} 

void Server::joinCommand(int clientFd, std::vector<std::string> params)
{
  Client *client = _clientsMap[clientFd];
  std::string msg = ":" + client->getNickname() + "!" + client->getUsername() + "@" + client->getIp();
    if (params.empty())
        return (msgToClient(clientFd, ":" + _serveurName + " 461 " + client->getNickname() + " JOIN :Not enough parameters"));
    if (!client->getReg())
        return (msgToClient(clientFd, ":" + _serveurName + " 451 " + client->getNickname() + " :You have not registered"));
    std::string channelName = params[0];
    if (channelName == "0")
    {
        std::vector<Channel*> joined = client->getChannelJoin();
        for (size_t i = 0; i < joined.size(); i++)
        {
            std::vector<std::string> partArgs;
            partArgs.push_back(joined[i]->getName());
            partCommand(clientFd, partArgs);
        }
        return;
    }
    if (channelName[0] != '#' && channelName[0] != '&')
        return (msgToClient(clientFd, ":" + _serveurName + " 403 " + client->getNickname() + " " + channelName + " :No such channel"));
    Channel *chan;
    std::map<std::string, Channel*>::iterator it = _channelsMap.find(toUpper(channelName));
    if (it == _channelsMap.end())
    {
        std::string keyName = toUpper(channelName);
        chan = new Channel(channelName);
        _channelsMap[keyName] = chan;
        chan->addMember(client);
        chan->addOperator(client);
        client->addChannelJoin(chan);
        msg += " JOIN " + channelName;
        chan->broadcast(msg, -1); 
        msgToClient(clientFd, ":" + _serveurName + " 331 " + client->getNickname() + " " + channelName + " :No topic is set");
        msgToClient(clientFd,  ":" + _serveurName + " 353 " + client->getNickname() + " = " + channelName + " :" + chan->getUserList());
        msgToClient(clientFd,  ":" + _serveurName + " 366 "  + client->getNickname() + " " + channelName + " :End of /NAMES list");
    }
    else
    {
        chan = it->second;
        if (chan->isMember(client))
            return;
        if  (chan->getModeInvite() && !chan->isInvited(client->getNickname()))
            return ( msgToClient(clientFd, ":" + _serveurName + " 473 " + client->getNickname() + " " + channelName + " :Cannot join channel (+i)"));
        if (chan->getModeKey())
        {
            if (params.size() < 2 || chan->getKey() != params[1])
                return (msgToClient(clientFd, ":" + _serveurName + " 475 " + client->getNickname() + " " + channelName + " :Cannot join channel (+k)"));
        }
        if (chan->getLimit() && chan->getUserCount() >= static_cast <size_t> (chan->getLimit()))
            return (msgToClient(clientFd, ":" + _serveurName + " 471 " + client->getNickname() + " " + channelName + " :Cannot join channel (+l)"));
        chan->addMember(client);
        client->addChannelJoin(chan);
        msg += " JOIN " + channelName;
        chan->broadcast(msg, -1);
        if (chan->getTopic().empty())
          msgToClient(clientFd, ":" + _serveurName + " 331 " + client->getNickname() + " " + channelName + " :No topic is set");
        else
          msgToClient(clientFd, ":" + _serveurName + " 332 " + client->getNickname() + " " + channelName + " :" + chan->getTopic());
        msgToClient(clientFd, ":" + _serveurName +  " 353 " + client->getNickname() + " = " + channelName + " :" + chan->getUserList());
        msgToClient(clientFd, ":" + _serveurName + " 366 " + client->getNickname() + " " + channelName + " :End of /NAMES list");
        if (chan->getModeInvite())
            chan->removeInvited(client->getNickname());
    }
}

void Server::partCommand(int clientFd, std::vector<std::string> params)
{
    Client *client = _clientsMap[clientFd];
    if (params.empty())
        return (msgToClient(clientFd, ":" + _serveurName + " 461 " + client->getNickname() + " PART :Not enough parameters"));
    if (!client->getReg())
        return (msgToClient(clientFd, ":" + _serveurName + " 451 " + client->getNickname() + " :You have not registered"));
    std::string channelName = toUpper(params[0]);
    if (channelName[0] != '#' && channelName[0] != '&')
        return (msgToClient(clientFd, ":" + _serveurName + " 403 " + client->getNickname() + " " + channelName + " :No such channel"));
    Channel *chan;
    std::map<std::string, Channel*>::iterator it = _channelsMap.find(channelName);
    if (it == _channelsMap.end())
        return (msgToClient(clientFd, ":" + _serveurName + " 403 " + client->getNickname() + " " + channelName + " :No such channel"));
    chan = it->second;
    if (!chan->isMember(client))
        return (msgToClient(clientFd, ":" + _serveurName + " 442 " + client->getNickname() + " " + channelName + " :You're not on that channel"));
    std::string reason = (params.size() > 1) ? params[1] : "Leaving";
    std::string msg = ":" + client->getNickname() + "!" + client->getUsername() + "@" + client->getIp();
    msg += " PART " + channelName + " :" + reason;
    chan->broadcast(msg, -1);
    if (chan->isOperator(client))
        chan->removeOperator(client);
    chan->removeMember(client);
    client->suppChannelJoin(chan);
    if (chan->getUserCount() == 0)
    {
        _channelsMap.erase(channelName);
        delete chan;
        std::cout << "[INFO] Channel " << channelName << " deleted (empty)." << std::endl;
    }
}

void Server::kickCommand(int clientFd, std::vector<std::string> params)
{
    Client *client = _clientsMap[clientFd];
    if (params.size() < 2 )
        return (msgToClient(clientFd, ":" + _serveurName + " 461 " + client->getNickname() + " KICK :Not enough parameters"));
    if (!client->getReg())
        return (msgToClient(clientFd, ":" + _serveurName + " 451 " + client->getNickname() + " :You have not registered"));
    std::string channelName = toUpper(params[0]);
    if (channelName[0] != '#' && channelName[0] != '&')
        return (msgToClient(clientFd, ":" + _serveurName + " 403 " + client->getNickname() + " " + channelName + " :No such channel"));
    std::map<std::string, Channel*>::iterator it = _channelsMap.find(channelName);
    if (it == _channelsMap.end())
        return (msgToClient(clientFd, ":" + _serveurName + " 403 " + client->getNickname() + " " + channelName + " :No such channel"));
    Channel *chan = it->second;
    if (!chan->isMember(client))
        return (msgToClient(clientFd, ":" + _serveurName + " 442 " + client->getNickname() + " " + channelName + " :You're not on that channel"));
    if (!chan->isOperator(client))
        return (msgToClient(clientFd, ":" + _serveurName + " 482 " + client->getNickname() + " " + channelName + " :You're not channel operator"));
    Client *destClient = getClientNick(params[1]);
    if (destClient == NULL || !chan->isMember(destClient))
        return (msgToClient(clientFd, ":" + _serveurName + " 441 " + client->getNickname() + " " + params[1] + " " + chan->getName() + " :They aren't on that channel"));
    std::string reason = (params.size() > 2) ? params[2] : client->getNickname();
    std::string msg = ":" + client->getNickname() + "!" + client->getUsername() + "@" + client->getIp();
    msg += " KICK " + channelName + " " + destClient->getNickname() + " :" + reason;
    chan->broadcast(msg, -1);
    if (chan->isOperator(destClient))
        chan->removeOperator(destClient);
    chan->removeMember(destClient);
    destClient->suppChannelJoin(chan);
    if (chan->getUserCount() == 0)
    {
        _channelsMap.erase(channelName);
        delete chan;
    }
}

void Server::inviteCommand(int clientFd, std::vector<std::string> params)
{
    Client *client = _clientsMap[clientFd];
    if (params.size() < 2 || params[0].empty() || params[1].empty())
        return (msgToClient(clientFd, ":" + _serveurName + " 461 " + client->getNickname() + " INVITE :Not enough parameters"));
    if (!client->getReg())
        return (msgToClient(clientFd, ":" + _serveurName + " 451 " + client->getNickname() + " :You have not registered"));
    std::string channelName = toUpper(params[0]);
    if (channelName[0] != '#' && channelName[0] != '&')
      return (msgToClient(clientFd, ":" + _serveurName + " 403 " + client->getNickname() + " " + params[0] + " :No such channel"));
    std::map<std::string, Channel*>::iterator it = _channelsMap.find(channelName);
    if (it == _channelsMap.end())
        return (msgToClient(clientFd, ":" + _serveurName + " 403 " + client->getNickname() + " " + channelName + " :No such channel"));
    Channel *chan = it->second;
    Client *clientDest = getClientNick(params[1]);
    if (clientDest == NULL)
        return (msgToClient(clientFd, ":" + _serveurName + " 401 " + client->getNickname() + " " + clientDest->getNickname() + " :No such nick/channel"));
    if (!chan->isMember(client))
        return (msgToClient(clientFd, ":" + _serveurName + " 442 " + client->getNickname() + " " + channelName + " :You're not on that channel"));
    if (chan->isMember(clientDest))
        return (msgToClient(clientFd, ":" + _serveurName + " 443 " + client->getNickname() + " " + clientDest->getNickname() + " " + channelName + " :is already on channel"));
    if (chan->getModeInvite() && !chan->isOperator(client))
        return (msgToClient(clientFd, ":" + _serveurName + " 482 " + client->getNickname() + " " + channelName + " :You're not channel operator"));
    chan->addInvited(clientDest->getNickname());
    std::string msg = ":" + client->getNickname() + "!" + client->getUsername() + "@" + client->getIp();
    msgToClient(clientDest->getFd(), msg + " INVITE " + clientDest->getNickname() + " " + channelName);
    msgToClient(clientFd, ":" + _serveurName + " 341 " + client->getNickname() + " " + clientDest->getNickname() + " " + channelName);
}

void Server::topicCommand(int clientFd, std::vector<std::string> params)
{
    Client *client = _clientsMap[clientFd];
    if (params.empty() || params[0].empty())
        return (msgToClient(clientFd, ":" + _serveurName + " 461 " + client->getNickname() + " TOPIC :Not enough parameters"));
    if (!client->getReg())
        return (msgToClient(clientFd, ":" + _serveurName + " 451 " + client->getNickname() + " :You have not registered"));
    std::string channelName = toUpper(params[0]);
    if (channelName[0] != '#' && channelName[0] != '&')
        return (msgToClient(clientFd, ":" + _serveurName + " 403 " + client->getNickname() + " " + channelName + " :No such channel"));
    std::map<std::string, Channel*>::iterator it = _channelsMap.find(channelName);
    if (it == _channelsMap.end())
        return (msgToClient(clientFd, ":" + _serveurName + " 403 " + client->getNickname() + " " + channelName + " :No such channel"));
    Channel *chan = it->second;
    if (!chan->isMember(client))
        return (msgToClient(clientFd, ":" + _serveurName + " 442 " + client->getNickname() + " " + channelName + " :You're not on that channel"));
    if (params.size() == 1)
    {
        if (chan->getTopic().empty())
            return (msgToClient(clientFd, ":" + _serveurName + " 331 " + client->getNickname() + " " + channelName + " :No topic is set"));
        else
        {
            msgToClient(clientFd, ":" + _serveurName + " 332 " + client->getNickname() + " " + channelName + " :" + chan->getTopic());
            std::stringstream ss;
            ss << chan->getTopicTime();
            msgToClient(clientFd, ":" + _serveurName + " 333 " + client->getNickname() + " " + channelName + " " + chan->getTopicSetter() + " " + ss.str());
        }
    }
    else
    {
        if (chan->getTopicRestrict() && !chan->isOperator(client))
            return (msgToClient(clientFd, ":" + _serveurName + " 482 " + client->getNickname() + " " + channelName + " :You're not channel operator"));
        chan->setTopic(params[1]);
        chan->setTopicTime(time(NULL));
        chan->setTopicSetter(client->getNickname());
        std::string msg = ":" + client->getNickname() + "!" + client->getUsername() + "@" + client->getIp();
        msg += " TOPIC " + channelName + " :" + params[1];
        chan->broadcast(msg, clientFd);
    }
}

void Server::modeCommand(int clientFd, std::vector<std::string> params)
{
    Client *client = _clientsMap[clientFd];
    if (params.size() < 1 || params[0].empty())
      return (msgToClient(clientFd, ":" + _serveurName + " 461 " + client->getNickname() + " MODE :Not enough parameters"));
    if (!client->getReg())
        return (msgToClient(clientFd, ":" + _serveurName + " 451 " + client->getNickname() + " :You have not registered"));
    std::string channelName = toUpper(params[0]);
    if (channelName[0] != '#' && channelName[0] != '&')
        return (msgToClient(clientFd, ":" + _serveurName + " 403 " + client->getNickname() + " " + channelName + " :No such channel"));
    if (_channelsMap.find(channelName) == _channelsMap.end())
        return (msgToClient(clientFd, ":" + _serveurName + " 403 " + client->getNickname() + " " + channelName + " :No such channel"));
    Channel *chan = _channelsMap[channelName];
    if (!chan->isMember(client))
        return (msgToClient(clientFd, ":" + _serveurName + " 442 " + client->getNickname() + " " + channelName + " :You're not on that channel"));
    if (params.size() == 1)
    {
        std::string mode = chan->getMode();
        if (mode.empty())
          mode = "*";
        return (msgToClient(clientFd, ":" + _serveurName + " 324 " + client->getNickname() + " " + channelName + " " + mode));
    }
    if (!chan->isOperator(client))
        return (msgToClient(clientFd, ":" + _serveurName + " 482 " + client->getNickname() + " " + channelName + " :You're not channel operator"));
    std::string flag = params[1], symbol = "",  args = "";
    bool add = true;
    size_t index = 2;
    for (size_t i = 0; i < flag.size(); i++)
    {
        char c = flag[i];
        if (c == '+' || c == '-')
        {
            add = c == '+' ? true : false;
            symbol += c;
            continue;
        }
        std::string p;
        p = (index < params.size()) ? params[index] : "";
        bool ok = false;
        if (c == 'i')
        {
            chan->setModeInvite(add);
            ok = true;
        }
        else if (c == 't')
        {
            chan->setModeTopic(add);
            ok = true;
        }
        else if (c == 'k')
        {
            if (!add)
                chan->setModeKey(false, "");
            else if (!p.empty())
            {
                chan->setModeKey(true, p);
                index++;
                args += " " + p;
            }
            ok = true;
        }
        else if (c == 'l')
        {
            if (!add)
                chan->setLimit(false, 0);
            else if (!p.empty() && std::atoi(p.c_str()) > 0)
            {
                chan->setLimit(true, std::atoi(p.c_str()));
                index++;
                args += " " + p;
            }
            ok = true;
        }
        else if (c == 'o')
        {
            Client *clientDest = getClientNick(p);
            if (clientDest && chan->isMember(clientDest))
            {
                add ? chan->addOperator(clientDest) : chan->removeOperator(clientDest);
                index++;
                args += " " + p;
                ok = true;
            }
            else
                clientDest ? msgToClient(clientFd, "401 " + p + " :No such nick") : msgToClient(clientFd, "403 " + channelName + " :No such channel");
        }
        else
            msgToClient(clientFd, "472 " + std::string(1, c) + " :Unknown mode");
        if (ok)
            symbol += c;
    }
    if (!symbol.empty())
        chan->broadcast(":" + client->getNickname() + " MODE " + channelName + " " + symbol + args + "\r\n", -1);
}

Channel* Server::getChannel(std::string name)
{
  std::map<std::string, Channel*>::iterator it = _channelsMap.find(name);
  if (it != _channelsMap.end())
        return it->second;
    return NULL;
}

Client* Server::getClientNick(std::string nickname)
{
    for (std::map<int, Client*>::iterator it = _clientsMap.begin(); it != _clientsMap.end(); ++it)
    {
        if (it->second->getNickname() == nickname)
            return it->second;
    }
    return NULL;
}

Client* Server::getClientFd(int clientFd)
{
    std::map<int, Client*>::iterator it = _clientsMap.find(clientFd);
    if (it != _clientsMap.end())
        return it->second;
    return NULL;
}

