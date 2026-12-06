/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Whos.cpp                                           :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rmedeiro <rmedeiro@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/08 21:21:36 by rmedeiro          #+#    #+#             */
/*   Updated: 2026/12/06 20:19:21 by rmedeiro         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/Server.hpp"
#include "../../includes/Client.hpp"
#include "../../includes/Utils.hpp"

int Server::who_cmd(Client &client, const std::vector<std::string> &params)
{
	std::map<std::string, Channel>::iterator chanit;
	std::map<int, Client *>::iterator 		 clienit;
	std::map<int, Client>::iterator 		 it;
	std::string 							 mask;
	std::string 							 info;
	std::string 							 flags;
	bool 									 only_opers;

	mask = "*";
	if (!params.empty() && !params[0].empty() && params[0] != "0")
		mask = params[0];
	only_opers = (params.size() > 1 && params[1] == "o");
	chanit = this->_channels.find(irc_lower(mask));
	if (chanit != this->_channels.end())
	{
		clienit = chanit->second.getClients().begin();
		while (clienit != chanit->second.getClients().end())
		{
			if (!clienit->second->get_registered() || clienit->second->get_quit() || (only_opers && !clienit->second->is_server_op()))
			{
				clienit++;
				continue ;
			}
			flags = "H";
			if (clienit->second->is_away())
				flags = "G";
			if (clienit->second->is_server_op())
				flags += "*";
			if (chanit->second.getChannops().count(clienit->first))
				flags += "@";
			info = chanit->second.getName() + " " + clienit->second->get_user() + " " + clienit->second->get_host_ip() + " " + this->_name + " " + clienit->second->get_nick() + " " + flags;
			this->send_reply(client, RPL_WHOREPLY, info, "0 " + clienit->second->get_realname());
			clienit++;
		}
	}
	else
	{
		it = this->_clients.begin();
		while (it != this->_clients.end())
		{
			if (!it->second.get_registered() || it->second.get_quit() || (only_opers && !it->second.is_server_op()))
			{
				it++;
				continue ;
			}
			if (!match_wildcard(mask, it->second.get_nick(), 0, 0) && !match_wildcard(mask, it->second.get_user(), 0, 0)
				&& !match_wildcard(mask, it->second.get_host_ip(), 0, 0) && !match_wildcard(mask, this->_name, 0, 0) && !match_wildcard(mask, it->second.get_realname(), 0, 0))
			{
				it++;
				continue ;
			}
			flags = "H";
			if (it->second.is_away())
				flags = "G";
			if (it->second.is_server_op())
				flags += "*";
			info = "* " + it->second.get_user() + " " + it->second.get_host_ip() + " " + this->_name + " " + it->second.get_nick() + " " + flags;
			this->send_reply(client, RPL_WHOREPLY, info, "0 " + it->second.get_realname());
			it++;
		}
	}
	this->send_reply(client, RPL_ENDOFWHO, mask, "");
	return (0);
}

int Server::whois_cmd(Client &client, const std::vector<std::string> &params)
{
	std::map<std::string, Channel>::iterator chanit;
	std::map<int, Client>::iterator 		 clienit;
	std::vector<std::string> 				 users;
	std::string 							 channels;
	std::string 							 nick;
	size_t 									 i;

	if (params.empty() || params[0].empty())
		return (ERR_NONICKNAMEGIVEN);
	if (params.size() > 1)
		return (ERR_NEEDMOREPARAMS);
	users = ft_split(params[0], ',');
	if (users.empty())
		return (ERR_NONICKNAMEGIVEN);
	i = 0;
	while (i < users.size())
	{
		channels.clear();
		clienit = this->reverseClientSearch(users[i]);
		if (clienit == this->_clients.end() || !clienit->second.get_registered() || clienit->second.get_quit())
		{
			this->send_error(client, ERR_NOSUCHNICK, users[i]);
			this->send_reply(client, RPL_ENDOFWHOIS, users[i], "");
			i++;
			continue ;
		}
		nick = clienit->second.get_nick();
		this->send_reply(client, RPL_WHOISUSER, nick, clienit->second.get_user() + " " + clienit->second.get_host_ip() + " * :" + clienit->second.get_realname());
		this->send_reply(client, RPL_WHOISSERVER, nick, this->_name + " :IRC Server");
		if (clienit->second.is_away())
			this->send_reply(client, RPL_AWAY, nick, clienit->second.get_away_msg());
		if (clienit->second.is_server_op())
			this->send_reply(client, RPL_WHOISOPERATOR, nick, "");
		chanit = this->_channels.begin();
		while (chanit != this->_channels.end())
		{
			if (chanit->second.getClients().count(clienit->first))
			{
				if (!channels.empty())
					channels += " ";
				if (chanit->second.getChannops().count(clienit->first))
					channels += "@";
				channels += chanit->second.getName();
			}
			chanit++;
		}
		if (!channels.empty())
			this->send_reply(client, RPL_WHOISCHANNELS, nick, channels);
		this->send_reply(client, RPL_ENDOFWHOIS, nick, "");
		i++;
	}
	return (0);
}
