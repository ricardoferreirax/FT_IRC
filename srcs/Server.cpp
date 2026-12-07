/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rmedeiro <rmedeiro@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/09/28 05:42:35 by rmedeiro          #+#    #+#             */
/*   Updated: 2026/12/07 10:09:10 by rmedeiro         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../bonus/includes/Bot.hpp"
#include "../includes/Channels.hpp"
#include "../includes/Server.hpp"
#include "../includes/Utils.hpp"
#include <arpa/inet.h>
#include <cstring>
#include <cerrno>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

Server::Server(const std::string &port, const std::string &pass)
{
	time_t now;

	this->_port = validate_port(port);
	if (pass.empty())
		throw std::runtime_error("IRC: a server password is required!");
	this->_pass = pass;
	this->_listen_fd = -1;
	this->_epoll_fd = -1;
	this->_name = "ircserv";
	now = time(NULL);
	this->_date = ctime(&now);
	if (!this->_date.empty())
		this->_date.erase(this->_date.size() - 1);
	this->_opers["admin"] = "sudo";
	this->_restart = false;
	// this->init_bots();
}

Server::~Server()
{
	this->close_connections(SERVER_SHUTDOWN, -1);
}

std::string Server::getName(void) const
{
	return (this->_name);
}

std::map<int, Client> &Server::getClients(void)
{
	return (this->_clients);
}

int Server::get_epoll_fd() const
{
	return (this->_epoll_fd);
}

Bot *Server::findBot(const std::string &nick)
{
	std::map<std::string, Bot>::iterator botit;

	botit = this->_bots.find(irc_lower(nick));
	if (botit == this->_bots.end())
		return (NULL);
	return (&botit->second);
}

bool Server::isBotNick(const std::string &nick) const
{
	return (this->_bots.count(irc_lower(nick)) > 0);
}

Bot *Server::findBot_byRequest(int fd)
{
	std::map<std::string, Bot>::iterator botit = this->_bots.begin();
	while (botit != this->_bots.end())
	{
		if (botit->second.get_request(fd))
			return (&botit->second);
		botit++;
	}
	return (NULL);
}

void Server::init_bots(void)
{
	try
	{
		Bot bot("Miku", "bots/MikuSmaller.conf");

		bot.set_epoll_fd(this->_epoll_fd);
		this->_bots.insert(std::make_pair(irc_lower("Miku"), bot));
	}
	catch (const std::exception &e)
	{
		std::cerr << "IRC: bot failed: " << e.what() << std::endl;
	}
}

void Server::notify_quit(Client &client, const std::string &reason)
{
	std::map<std::string, Channel>::iterator chanit;
	std::map<int, Client *>::iterator 		 it;
	std::set<int> 							 notified;
	int 									 fd;

	fd = client.get_client_fd();
	chanit = this->_channels.begin();
	while (chanit != this->_channels.end())
	{
		if (chanit->second.getClients().count(fd))
		{
			it = chanit->second.getClients().begin();
			while (it != chanit->second.getClients().end())
			{
				if (it->first != fd && it->second->get_registered() && !it->second->get_quit() && notified.insert(it->first).second)
					this->send_cmd(client, *it->second, "QUIT :" + reason);
				it++;
			}
		}
		chanit++;
	}
}

void Server::disconnect_client(int fd)
{
	std::map<std::string, Channel>::iterator chanit;
	std::map<int, Client>::iterator 		 clienit;
	std::map<std::string, Bot>::iterator 	 botit;
	int 									 ret;

	clienit = this->_clients.find(fd);
	if (clienit == this->_clients.end())
		return ;
	if (clienit->second.get_registered() && !clienit->second.get_quit())
		this->notify_quit(clienit->second, "Connection closed");
	botit = this->_bots.begin();
	while (botit != this->_bots.end())
	{
		botit->second.cleanup(CLIENT_DISCONNECTED, fd, NULL);
		botit++;
	}
	chanit = this->_channels.begin();
	while (chanit != this->_channels.end())
	{
		chanit->second.getInvites().erase(fd);
		if (chanit->second.getClients().count(fd))
		{
			ret = chanit->second.leaveChannel(clienit->second);
			if (ret == -1)
			{
				this->_channels.erase(chanit++);
				continue ;
			}
			if (ret > 0)
				this->notify_new_op(chanit->second, ret);
		}
		chanit++;
	}
	if (this->_epoll_fd != -1)
		epoll_ctl(this->_epoll_fd, EPOLL_CTL_DEL, fd, NULL);
	close(fd);
	this->_clients.erase(clienit);
	std::cout << "\n\033[1;31m- Client " << fd << " disconnected\033[0m\n\n";
}

void Server::close_connections(close_type type, int fd)
{
	std::map<int, Client>::iterator 	 clienit;
	std::map<std::string, Bot>::iterator botit;

	if (type == CLIENT_DISCONNECT)
	{
		this->disconnect_client(fd);
		return ;
	}
	if (type != SERVER_SHUTDOWN && type != SERVER_RESTART)
		return ;
	botit = this->_bots.begin();
	while (botit != this->_bots.end())
	{
		botit->second.cleanup(BOT_SHUTDOWN, -1, NULL);
		botit++;
	}
	this->_bots.clear();
	this->_channels.clear();
	clienit = this->_clients.begin();
	while (clienit != this->_clients.end())
	{
		close(clienit->first);
		clienit++;
	}
	this->_clients.clear();
	if (this->_listen_fd != -1)
	{
		close(this->_listen_fd);
		this->_listen_fd = -1;
	}
	if (this->_epoll_fd != -1)
	{
		close(this->_epoll_fd);
		this->_epoll_fd = -1;
	}
	if (type == SERVER_RESTART)
		std::cout << "[SERVER] Restarting...!" << std::endl;
	else
		std::cout << "[SERVER] Closed!" << std::endl;
}

// listen() changes socket into a listening socket ready to accept connections
void Server::start_socket()
{
	sockaddr_in	server_addr;
	int			socket_opt;

	std::memset(&server_addr, 0, sizeof(server_addr));
	this->_listen_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (this->_listen_fd < 0)
		throw std::runtime_error("IRC: socket() failed.");
	server_addr.sin_family = AF_INET;
	server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
	server_addr.sin_port = htons(this->_port);
	socket_opt = 1;
	if (setsockopt(this->_listen_fd, SOL_SOCKET, SO_REUSEADDR, &socket_opt, sizeof(socket_opt)) < 0)
		throw std::runtime_error("IRC: setsockopt() failed.");
	if (fcntl(this->_listen_fd, F_SETFL, O_NONBLOCK) < 0)
		throw std::runtime_error("IRC: fcntl() failed.");
	if (bind(this->_listen_fd, (sockaddr *)&server_addr, sizeof(server_addr)) < 0)
		throw std::runtime_error("IRC: bind() failed.");
	if (listen(this->_listen_fd, SOMAXCONN) < 0)
		throw std::runtime_error("IRC: listen() failed.");
	std::cout << "\n[SERVER] Listening on all interfaces (0.0.0.0:" << this->_port << ")" << std::endl;
}

// give bot same epoll fd used by server, bot registers its sockets w/out creating other epoll
// epoll_wait wait till at least one registered socket have events -> return nb of ready events
void Server::monitor_epoll_events()
{
	epoll_event event;
	epoll_event events[10];
	int 		ready;
	int 		i;

	this->_epoll_fd = epoll_create1(0);
	if (this->_epoll_fd < 0)
		throw std::runtime_error("IRC: epoll_create1() failed.");
	this->init_bots();
	event.events = EPOLLIN;
	event.data.fd = this->_listen_fd;
	if (epoll_ctl(this->_epoll_fd, EPOLL_CTL_ADD, this->_listen_fd, &event) < 0)
		throw std::runtime_error("IRC: epoll_ctl() failed.");
	while (alive)
	{
		if (this->_restart)
		{
			this->close_connections(SERVER_RESTART, -1);
			this->start_socket();
			this->_epoll_fd = epoll_create1(0);
			if (this->_epoll_fd < 0)
				throw std::runtime_error("IRC: epoll_create1() failed.");
			this->init_bots();
			event.events = EPOLLIN;
			event.data.fd = this->_listen_fd;
			if (epoll_ctl(this->_epoll_fd, EPOLL_CTL_ADD, this->_listen_fd, &event) < 0)
				throw std::runtime_error("IRC: epoll_ctl() failed.");
			this->_restart = false;
			std::cout << "[SERVER] Restarted successfully!" << std::endl;
			continue ;
		}
		ready = epoll_wait(this->_epoll_fd, events, 10, 1000);
		if (ready < 0)
		{
			if (!alive)
				break ;
			if (errno == EINTR)
				continue ;
			throw std::runtime_error("IRC: epoll_wait() failed.");
		}
		i = 0;
		while (i < ready && alive)
		{
			this->handle_epoll_event(events[i].data.fd, events[i].events);
			if (this->_restart)
				break ;
			i++;
		}
	}
}

// EPOLLIN on listening socket -> a new client connection is waiting -> accept it
// EPOLLIN on client socket -> has incoming data ready to be received -> read data FROM client
// EPOLLOUT on client socket -> is ready to send pending data -> write data TO client
int Server::handle_epoll_event(int fd, int events)
{
	Bot *bot;
	int  ret;

	if (fd == this->_listen_fd)
	{
		if (events & EPOLLIN)
			this->accept_client();
		return (SOCKET_SUCCESS);
	}
	bot = this->findBot_byRequest(fd);
	if (bot)
	{
		bot->handle_bot_event(*this, fd, events);
		return (SOCKET_SUCCESS);
	}
	if (this->_clients.find(fd) == this->_clients.end())
		return (SOCKET_ERROR);
	if (events & EPOLLERR)
	{
		this->close_connections(CLIENT_DISCONNECT, fd);
		return (SOCKET_ERROR);
	}
	if ((events & EPOLLIN) && !this->_clients[fd].get_quit())
	{
		ret = this->handle_socket_data(fd, EPOLLIN, CLIENT_SOCKET);
		if (ret == SOCKET_ERROR)
		{
			this->close_connections(CLIENT_DISCONNECT, fd);
			return (SOCKET_ERROR);
		}
	}
	if (this->_restart)
		return (SOCKET_SUCCESS);
	if (this->_clients.find(fd) == this->_clients.end())
		return (SOCKET_SUCCESS);
	if ((events & EPOLLHUP) && (!(events & EPOLLIN) || this->_clients[fd].get_quit()))
	{
		this->close_connections(CLIENT_DISCONNECT, fd);
		return (SOCKET_ERROR);
	}
	if (events & EPOLLOUT)
	{
		ret = this->handle_socket_data(fd, EPOLLOUT, CLIENT_SOCKET);
		if (ret == SOCKET_ERROR)
		{
			this->close_connections(CLIENT_DISCONNECT, fd);
			return (SOCKET_ERROR);
		}
	}
	return (SOCKET_SUCCESS);
}

// accept() return a new fd for that client and store its address in client_addr
// sin_addr stores ipv4 address in network byte order, inet_ntoa() converts this address from binary to readable string
void Server::accept_client()
{
	epoll_event	event;
	sockaddr_in	client_addr;
	socklen_t	addr_len;
	int			client_fd;

	addr_len = sizeof(client_addr);
	client_fd = accept(this->_listen_fd, (sockaddr *)(&client_addr), &addr_len);
	if (client_fd < 0)
		return ;
	if (fcntl(client_fd, F_SETFL, O_NONBLOCK) < 0)
	{
		close(client_fd);
		return ;
	}
	event.events = EPOLLIN;
	event.data.fd = client_fd;
	if (epoll_ctl(this->_epoll_fd, EPOLL_CTL_ADD, client_fd, &event) < 0) // add socket to epoll to monitor incoming data
	{
		close(client_fd);
		return ;
	}
	try
	{
		this->_clients[client_fd] = Client(client_fd);
		this->_clients[client_fd].set_host_ip(inet_ntoa(client_addr.sin_addr));
	}
	catch (const std::exception &e)
	{
		epoll_ctl(this->_epoll_fd, EPOLL_CTL_DEL, client_fd, NULL);
		close(client_fd);
		this->_clients.erase(client_fd);
		std::cerr << "IRC: Client initialization failed: " << e.what() << std::endl;
		return ;
	}
	std::cout << "\n\033[1;32m" << "+ CLIENT " << client_fd << " CONNECTED" << "\033[0m\n";
}

void Server::execute_cmd(Client &client, const std::string &cmd, const std::vector<std::string> &params)
{
	typedef int (Server::*Cmd)(Client &, const std::vector<std::string> &);
	std::map<std::string, Cmd>::iterator it;
	std::map<std::string, Cmd> 			 cmds;
	int 								 ret;

	cmds["PASS"] = &Server::pass_cmd;
	cmds["NICK"] = &Server::nick_cmd;
	cmds["USER"] = &Server::user_cmd;
	// cmds["FAST"] = &Server::fast_cmd;
	cmds["JOIN"] = &Server::join_cmd;
	cmds["INVITE"] = &Server::invite_cmd;
	cmds["TOPIC"] = &Server::topic_cmd;
	cmds["MODE"] = &Server::mode_cmd;
	cmds["PART"] = &Server::part_cmd;
	cmds["KICK"] = &Server::kick_cmd;
	cmds["NAMES"] = &Server::names_cmd;
	cmds["PRIVMSG"] = &Server::privmsg_cmd;
	cmds["WHO"] = &Server::who_cmd;
	cmds["WHOIS"] = &Server::whois_cmd;
	cmds["HELP"] = &Server::help_cmd;
	cmds["AWAY"] = &Server::away_cmd;
	cmds["OPER"] = &Server::oper_cmd;
	cmds["RESTART"] = &Server::restart_cmd;
	cmds["KILL"] = &Server::kill_cmd;
	cmds["PING"] = &Server::ping_cmd;
	cmds["QUIT"] = &Server::quit_cmd;
	cmds["BOTADD"] = &Server::botadd_cmd;
	cmds["BOTDEL"] = &Server::botdel_cmd;
	cmds["BOTLIST"] = &Server::botlist_cmd;
	it = cmds.find(cmd);
	if (it == cmds.end())
	{
		this->send_error(client, ERR_UNKNOWNCOMMAND, cmd);
		return ;
	}
	if (!client.get_registered() && cmd != "PASS" && cmd != "NICK" && cmd != "USER"
		&& cmd != "HELP" && cmd != "PING" && cmd != "QUIT")
	{
		this->send_error(client, ERR_NOTREGISTERED, cmd);
		return ;
	}
	ret = (this->*(it->second))(client, params);
	if (client.get_quit() || this->_restart)
		return ;
	if (ret != 0)
	{
		this->send_error(client, ret, get_error_param(cmd, ret, params));
		return ;
	}
	if (!client.get_registered() && client.can_register())
	{
		client.set_registered(true);
		std::cout << "\n\033[1;36m" << "✓ CLIENT " << client.get_client_fd() << " REGISTERED\033[0m\n\n";
		this->send_reply(client, RPL_WELCOME, "", "Welcome to the Internet Relay Network " + client.get_nick() + "!" + client.get_user() + "@" + client.get_host_ip());
		this->send_reply(client, RPL_YOURHOST, "", "Your host is " + this->_name + ", running version 1.1");
		this->send_reply(client, RPL_CREATED, "", "This server was created " + this->_date);
		this->send_reply(client, RPL_MYINFO, this->_name + " 1.1 o itkolbn", "");
	}
}
