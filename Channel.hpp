#ifndef CHANNEL_HPP
#define CHANNEL_HPP

#include "Client.hpp"
#include <string>
#include <vector>

class Channel {
private:
  std::string _name;
  std::string _key;
  std::string _topic;
  std::string _topicSetter;
  time_t _topicTime;
  bool _inviteOnly;
  bool _topicRestrict;
  bool _hasKey;
  bool _hasLimit;
  int _limitUser;
  std::vector<Client *> _members;
  std::vector<Client *> _operators;
  std::vector<std::string> _invited;
  
  Channel();
  Channel(const Channel &other);
  Channel &operator=(const Channel &chan);

public:
  Channel(std::string name);
  ~Channel();
  std::string getName() const;
  std::string getKey() const;
  std::string getTopic() const;
  time_t getTopicTime() const;
  std::string getTopicSetter() const;

  // Mode getters
  bool getModeInvite() const;
  std::string getMode() const;
  bool getModeTopic() const;
  bool getTopicRestrict() const;
  bool getModeKey() const;
  int getLimit() const;
  size_t getUserCount();
  std::vector<Client *> getMembers();
  std::vector<Client *> getOperators();
  std::vector<std::string> getInvited();

  void setModeInvite(bool val);
  void setModeTopic(bool val);
  void setTopicRestrict(bool val);
  void setModeKey(bool val, std::string key);
  void setLimit(bool val, int limit);
  void setTopic(std::string t);
  void setTopicTime(time_t t);
  void setTopicSetter(std::string t);
  void setMembers(std::vector<Client *> members);
  void setOperators(std::vector<Client *> operators);
  void setInvited(std::vector<std::string> invited);

  void addMember(Client *client);
  void removeMember(Client *client); // Fait
  bool isMember(Client *client);

  void addOperator(Client *c);
  bool isOperator(Client *client);
  void removeOperator(Client *c);

  void addInvited(std::string nickname);
  void removeInvited(std::string nickname);
  bool isInvited(std::string nickname);

  void broadcast(std::string msg, int excludeFd);
  std::string getUserList();
};

#endif