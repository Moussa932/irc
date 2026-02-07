#ifndef SERVER_HPP
#define SERVER_HPP

#include "Channel.hpp"
#include "Client.hpp"
#include <arpa/inet.h>
#include <cstdlib>
#include <fcntl.h>
#include <map>
#include <netinet/in.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

class Server {
private:
  int _port;
  int _serverFd;
  std::string _pass;
  std::string _serveurName;
  std::string _serverInfo;
  std::vector<struct pollfd> _pollFds;
  std::map<int, Client *> _clientsMap;
  std::map<std::string, Channel *> _channelsMap;

  Server();
  Server(const Server &srv);
  Server &operator=(const Server &srv);

public:
  Server(int port, const std::string &pass); // Fait
  ~Server();

  void run();                                             // Fait
  void newClient();                                       // Fait
  bool clientActivities(int clientFd);                    // Fait
  void clientRemove(int clientFd);                        // Fait
  void serveurMotd(int clientFd);                         // Fait
  void clientRegister(int clientFd);                      // Fait
  std::vector<std::string> parseCmd(std::string line);    // Fait
  bool executeCmd(int clientFd, std::string line);        // Fait
  void msgToClient(int Clientfd, std::string msg);        // Fait
  void broadcastToChannel(int clientFd, std::string msg); // Fait
  bool isValidNick(const std::string& nickname);

  std::string toUpper(const std::string& str);

  void passCommand(int clientFd, std::vector<std::string> params);    // Fait
  void nickCommand(int clientFd, std::vector<std::string> params);    // Fait
  void userCommand(int clientFd, std::vector<std::string> params);    // Fait
  bool quitCommand(int clientFd, std::vector<std::string> params);    // Fait
  void pingCommand(int clientFd, std::vector<std::string> params);    // Fait
  void privmsgCommand(int clientFd, std::vector<std::string> params); // Fait
  void joinCommand(int clientFd, std::vector<std::string> params);    // Fait
  void partCommand(int clientFd, std::vector<std::string> params);    // Fait
  void kickCommand(int clientFd, std::vector<std::string> params);    // Fait
  void inviteCommand(int clientFd, std::vector<std::string> params);  // Fait
  void topicCommand(int clientFd, std::vector<std::string> params); // Fait
  void modeCommand(int clientFd, std::vector<std::string> params); // Fait

  Channel *getChannel(std::string name); // Fait
  Client *getClientNick(std::string nickname); // Fait
  Client *getClientFd(int clientFd); 
};

#endif