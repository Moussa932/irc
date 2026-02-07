#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <iostream>
#include <netinet/in.h>
#include <string>

class Channel;

class Client {
private:
  int _fd;
  std::string _nickname;
  std::string _username;
  std::string _realname;
  std::string _ip;
  std::string _buffer;
  std::string _recvBuffer;
  bool _auth;
  bool _registered;
  bool _pass;
  std::vector<Channel *> _channelsJoin;

  Client();
  Client(const Client &other);
  Client &operator=(const Client &iencli);

public:
  Client(int fd, std::string ip);
  ~Client();
  void addChannelJoin(Channel *channel);
  void suppChannelJoin(Channel *channel);


  // Getters
  int getFd() const;
  std::string getNickname() const;
  std::string getUsername() const;
  std::string getIp() const;
  std::string &getBuffer();
  std::string &getRcvBuffer();
  std::vector<Channel *> &getChannelJoin();
  bool getAuth() const;
  bool getReg() const;
  bool getPass() const;

  void setNickname(std::string n);
  void setUsername(std::string u);
  void setRealName(std::string r);
  void setAuth(bool b);
  void setReg(bool b);
  void setPass(bool b);

  // Buffer logic
  void addBuffer(std::string s);
  void clearBuffer();
  void removeBuffer(size_t len);

};

#endif