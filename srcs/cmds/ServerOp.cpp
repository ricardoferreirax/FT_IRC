/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   ServerOp.cpp                                       :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rmedeiro <rmedeiro@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/09 14:58:44 by rmedeiro          #+#    #+#             */
/*   Updated: 2026/12/06 20:29:36 by rmedeiro         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/Server.hpp"
#include "../../includes/Client.hpp"
#include "../../includes/Utils.hpp"

int Server::oper_cmd(Client &client, const std::vector<std::string> &params)
{
	std::map<std::string, std::string>::iterator it;
	std::map<int, Client>::iterator 			 clienit;

	if (!client.get_registered())
		return (ERR_NOTREGISTERED);
	if (params.size() < 2 || params[0].empty() || params[1].empty())
		return (ERR_NEEDMOREPARAMS);
	if (client.is_server_op())
	{
		log_info(client.get_client_fd(), client.get_nick() + " is already an IRC operator");
		this->send_reply(client, RPL_YOUREOPER, "", "");
		return (0);
	}
	it = this->_opers.find(params[0]);
	if (it == this->_opers.end() || it->second != params[1])
		return (ERR_PASSWDMISMATCH);
	client.set_server_op(true);
	this->send_reply(client, RPL_YOUREOPER, "", "");
	log_info(client.get_client_fd(), client.get_nick() + " is now an IRC operator");
	clienit = this->_clients.begin();
	while (clienit != this->_clients.end())
	{
		if (clienit->first != client.get_client_fd() && clienit->second.get_registered() && !clienit->second.get_quit()
			&& clienit->second.is_server_op())
		{
			this->send_notice(clienit->second, client.get_nick() + " is now an IRC operator");
		}
		clienit++;
	}
	return (0);
}

int Server::kill_cmd(Client &client, const std::vector<std::string> &params)
{
	std::map<int, Client>::iterator it;
	std::vector<std::string> 		quit;
	std::string 					nick;
	std::string 					reason;

	if (!client.is_server_op())
		return (ERR_NOPRIVILEGES);
	if (params.size() < 2 || params[0].empty() || params[1].empty())
		return (ERR_NEEDMOREPARAMS);
	nick = params[0];
	reason = params[1];
	it = this->reverseClientSearch(nick);
	if (it == this->_clients.end() || !it->second.get_registered() || it->second.get_quit())
	{
		this->send_error(client, ERR_NOSUCHNICK, nick);
		return (0);
	}
	nick = it->second.get_nick();
	if (it->first == client.get_client_fd())
		log_info(client.get_client_fd(), "Operator killed himself");
	else
		log_info(client.get_client_fd(), client.get_nick() + " killed " + nick + " (" + reason + ")");
	this->send_cmd(client, it->second, "KILL " + nick + " :" + reason);
	quit.push_back("Killed by " + client.get_nick() + " (" + reason + ")");
	this->quit_cmd(it->second, quit);
	return (0);
}

int Server::quit_cmd(Client &client, const std::vector<std::string> &params)
{
	std::map<std::string, Channel>::iterator chanit;
	std::map<int, Client>::iterator 		 it;
	std::string 							 reason;
	epoll_event 							 event;

	if (client.get_quit())
		return (0);
	if (params.empty() || params[0].empty())
		reason = "Client quit";
	else
		reason = params[0];
	it = this->_clients.begin();
	while (it != this->_clients.end())
	{
		if (it->first != client.get_client_fd() && it->second.get_registered() && !it->second.get_quit())
		{
			chanit = this->_channels.begin();
			while (chanit != this->_channels.end())
			{
				if (chanit->second.getClients().count(client.get_client_fd()) && chanit->second.getClients().count(it->first))
				{
					this->send_cmd(client, it->second, "QUIT :" + reason);
					break ;
				}
				chanit++;
			}
		}
		it++;
	}
	buffer_msg(client, "ERROR :Closing connection: " + client.get_nick() + " (" + reason + ")", this->_epoll_fd);
	event.events = EPOLLOUT;
	event.data.fd = client.get_client_fd();
	if (epoll_ctl(this->_epoll_fd, EPOLL_CTL_MOD, client.get_client_fd(), &event) < 0)
		throw std::runtime_error("IRC: epoll_ctl() failed.");
	client.set_quit(true);
	return (0);
}

int Server::restart_cmd(Client &client, const std::vector<std::string> &params)
{
	(void)params;

	if (!client.is_server_op())
		return (ERR_NOPRIVILEGES);
	log_info(client.get_client_fd(), client.get_nick() + " requested a server restart");
	this->_restart = true;
	return (0);
}

int Server::ping_cmd(Client &client, const std::vector<std::string> &params)
{
	if (params.empty() || params[0].empty())
		return (ERR_NOORIGIN);
	buffer_msg(client, ":" + this->_name + " PONG " + this->_name + " :" + params[0], this->_epoll_fd);
	return (0);
}
