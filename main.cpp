#include "Server.hpp"
#include "Client.hpp"
#include "Channel.hpp"

bool g_stop = false;

void signalHandler(int sig) 
{
    (void)sig;
    g_stop = true; 
}

static bool isValidPort(const char *portStr) 
{
    std::string port(portStr);
    for (size_t i = 0; i < port.length(); i++)
    {
        if (!std::isdigit(port[i]))
        {
            std::cerr << "Error: Port must contain only numbers." << std::endl;
            return false;
        }
    }
    int portNum = std::atoi(portStr);
    if (portNum < 0 || portNum > 65535)
    {
        std::cerr << "Error: Port must be between 1024 and 65535." << std::endl;
        return false;
    }
    return true;
}

bool isValidPass(const char* pass)
{
    if (pass == NULL || pass[0] == '\0')
    {
        std::cerr << "Error: Password cannot be empty." << std::endl;
        return false;
    }
    for (int i = 0; pass[i] != '\0'; i++)
    {
        if (pass[i] == ' ' || pass[i] == '\t')
        {
            std::cerr << "Error: Password cannot contain spaces." << std::endl;
            return false;
        }
    }
    return true;
}

int main(int ac, char **av) 
{
    if (ac != 3)
    {
        std::cerr << "Error: Incorrect number of arguments." << std::endl;
        return 1;
    }
    if (!isValidPort(av[1]) || !isValidPass(av[2]))
        return 1;
    signal(SIGINT, signalHandler);
    int port = atoi(av[1]);
    std::string pass = av[2];
    Server irc(port, pass);
    try 
    {
        while (!g_stop) 
            irc.run(); 
        std::cout << "The server shut down successfully." << std::endl;
    }
    catch (const std::exception& e)
    {
        std::cerr << "Fatal error :" << e.what() << std::endl;
        return 1;
    }
    return 0;
}