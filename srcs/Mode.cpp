/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Mode.cpp                                           :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rmedeiro <rmedeiro@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/26 17:31:45 by rmedeiro          #+#    #+#             */
/*   Updated: 2026/12/06 21:49:38 by rmedeiro         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../bonus/includes/Bot.hpp"
#include "../includes/Channels.hpp"
#include "../includes/Server.hpp"
#include "../includes/Utils.hpp"
#include <arpa/inet.h>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

t_modecmd	create_modecmd(bool needs_param, bool is_add, char flag, std::string param = "")
{
	t_modecmd	cmdmode;

	cmdmode.flag = flag;
	cmdmode.is_add = is_add;
	cmdmode.needs_param = needs_param;
	cmdmode.param = param;
	return (cmdmode);
}

std::map<int, Client>::iterator Server::reverseClientSearch(std::string nick)
{
	std::map<int, Client>::iterator clienit;

	clienit = this->_clients.begin();
	while(clienit != this->_clients.end())
	{
		if (same_nick(nick, clienit->second.get_nick()))
			break;
		clienit++;
	}
	return (clienit);
}

// +i/-i, +t/-t, -k and -l dont need param
// +k need key, +o/-o need nick, +l need limit and +b/-b need banmask
int	tokenize_mode_flags(const std::string &params, std::vector<t_modecmd> &flags, const std::vector<std::string> cmdargs, size_t arg_idx, char &invalid_flag)
{
	std::string arg;
	size_t 		i;
	bool 		is_add;
	bool 		needs_param;

	i = 0;
	is_add = true;
	invalid_flag = '\0';
	if (params.empty() || (params[0] != '+' && params[0] != '-'))
		return (-3);
	while (i < params.size())
	{
		arg = "";
		if (params[i] == '+')
		{
			if (i + 1 >= params.size() || params[i + 1] == '+' || params[i + 1] == '-')
				return (-3);
			is_add = true;
		}
		else if (params[i] == '-')
		{
			if (i + 1 >= params.size() || params[i + 1] == '+' || params[i + 1] == '-')
				return (-3);
			is_add = false;
		}
		else
		{
			if (params[i] != 'i' && params[i] != 't' && params[i] != 'k' && params[i] != 'o' && params[i] != 'l' && params[i] != 'b' && params[i] != 'n')
			{
				invalid_flag = params[i];
				return (-1);
			}
			needs_param = false;
			if (params[i] == 'o' || (params[i] == 'k' && is_add) || (params[i] == 'l' && is_add))
				needs_param = true;
			if (params[i] == 'b')
				needs_param = true;
			if (needs_param)
			{
				if (arg_idx >= cmdargs.size() || cmdargs[arg_idx].empty())
					return (-2);
				else
					arg = cmdargs[arg_idx]; // otherwise use next arg as param
				arg_idx++;
			}
			flags.push_back(create_modecmd(needs_param, is_add, params[i], arg));
		}
		i++;
	}
	return (0);
}

Channel *Server::validate_channel_op(Client &client, const std::string &channel_name)
{
	std::map<std::string, Channel>::iterator chanit;

	chanit = this->_channels.find(irc_lower(channel_name));
	if (chanit == this->_channels.end())
	{
		this->send_error(client, ERR_NOSUCHCHANNEL, channel_name);
		return (NULL);
	}
	if (!chanit->second.getChannops().count(client.get_client_fd()))
	{
		this->send_error(client, ERR_CHANOPRIVSNEEDED, chanit->second.getName());
		return (NULL);
	}
	return (&chanit->second);
}

bool Server::handle_imode(Client &client, std::string chan_name, t_modecmd flag)
{
	Channel *channel;

	channel = this->validate_channel_op(client, chan_name);
	if (!channel)
		return (false);
	if (channel->getMode().invite_only == flag.is_add)
	{
		if (flag.is_add)
			log_info(client.get_client_fd(), "Channel " + chan_name + " is already invite-only");
		else
			log_info(client.get_client_fd(), "Channel " + chan_name + " is already open to everyone");
		return (false);
	}
	channel->setMode(flag.is_add, channel->getMode().topic_restricted, channel->getMode().topic, channel->getMode().users, channel->getMode().key);
	if (flag.is_add)
		log_info(client.get_client_fd(), "Channel " + chan_name + " is now invite-only");
	else
		log_info(client.get_client_fd(), "Channel " + chan_name + " is no longer invite-only");
	return (true);
}

bool Server::handle_tmode(Client &client, std::string chan_name, t_modecmd flag)
{
	Channel *channel;

	channel = this->validate_channel_op(client, chan_name);
	if (!channel)
		return (false);
	if (channel->getMode().topic_restricted == flag.is_add)
	{
		if (flag.is_add)
			log_info(client.get_client_fd(), "Topic restriction is already enabled in " + chan_name);
		else
			log_info(client.get_client_fd(), "Topic restriction is already disabled in " + chan_name);
		return (false);
	}
	channel->setMode(channel->getMode().invite_only, flag.is_add, channel->getMode().topic, channel->getMode().users, channel->getMode().key);
	if (flag.is_add)
		log_info(client.get_client_fd(), "Only channel operators can change the topic in " + chan_name);
	else
		log_info(client.get_client_fd(), "All channel members can change the topic in " + chan_name);
	return (true);
}

bool Server::handle_kmode(Client &client, std::string chan_name, t_modecmd flag)
{
	Channel    *channel;
	std::string key;

	channel = this->validate_channel_op(client, chan_name);
	if (!channel)
		return (false);
	if (flag.is_add)
	{
		if (flag.param.empty())
		{
			this->send_error(client, ERR_NEEDMOREPARAMS, "MODE");
			return (false);
		}
		if (flag.param.find(',') != std::string::npos)
		{
			log_info(client.get_client_fd(), "Invalid channel key");
			return (false);
		}
		if (!channel->getMode().key.empty())
		{
			log_info(client.get_client_fd(), "Channel " + chan_name + " already has a key");
			this->send_error(client, ERR_KEYSET, chan_name);
			return (false);
		}
		key = flag.param;
	}
	else if (channel->getMode().key.empty())
	{
		log_info(client.get_client_fd(), "Channel " + chan_name + " does not have a key");
		return (false);
	}
	channel->setMode(channel->getMode().invite_only, channel->getMode().topic_restricted, channel->getMode().topic, channel->getMode().users, key);
	if (flag.is_add)
		log_info(client.get_client_fd(), "Channel key set for " + chan_name);
	else
		log_info(client.get_client_fd(), "Channel key removed from " + chan_name);
	return (true);
}

bool Server::handle_omode(Client &client, std::string chan_name, t_modecmd flag)
{
	std::map<int, Client *>::iterator it;
	std::map<int, Client>::iterator   clienit;
	Channel 						 *channel;
	std::string 					  nick;
	bool 							  is_op;

	channel = this->validate_channel_op(client, chan_name);
	if (!channel)
		return (false);
	clienit = this->reverseClientSearch(flag.param);
	if (clienit == this->_clients.end() || !clienit->second.get_registered() || clienit->second.get_quit())
	{
		this->send_error(client, ERR_NOSUCHNICK, flag.param);
		return (false);
	}
	nick = clienit->second.get_nick();
	if (!channel->getClients().count(clienit->first))
	{
		this->send_error(client, ERR_USERNOTINCHANNEL, nick + " " + chan_name);
		return (false);
	}
	is_op = channel->getChannops().count(clienit->first) != 0;
	if (is_op == flag.is_add)
	{
		if (flag.is_add)
			log_info(client.get_client_fd(), nick + " is already a channel operator in " + chan_name);
		else
			log_info(client.get_client_fd(), nick + " is already a regular member of " + chan_name);
		return (false);
	}
	if (flag.is_add)
	{
		channel->getChannops().insert(clienit->first);
		log_info(client.get_client_fd(), "Channel operator privileges granted to " + nick + " in " + chan_name);
	}
	else
	{
		channel->getChannops().erase(clienit->first);
		log_info(client.get_client_fd(), "Channel operator privileges removed from " + nick + " in " + chan_name);
	}
	if (channel->getChannops().empty())
	{
		it = channel->getClients().begin();
		while (it != channel->getClients().end())
		{
			if (it->first != clienit->first && it->second->get_registered() && !it->second->get_quit())
			{
				channel->getChannops().insert(it->first);
				break ;
			}
			it++;
		}
		if (channel->getChannops().empty())
			channel->getChannops().insert(clienit->first);
	}
	return (true);
}

bool Server::handle_lmode(Client &client, std::string chan_name, t_modecmd flag)
{
	Channel *channel;
	t_ulimit users;
	int 	 limit;

	channel = this->validate_channel_op(client, chan_name);
	if (!channel)
		return (false);
	users = channel->getMode().users;
	limit = 0;
	if (flag.is_add)
	{
		if (flag.param.empty())
		{
			this->send_error(client, ERR_NEEDMOREPARAMS, "MODE");
			return (false);
		}
		if (!convertToInt(flag.param, limit) || limit == 0)
		{
			log_info(client.get_client_fd(), "Invalid user limit: " + flag.param);
			return (false);
		}
	}
	if (users.u_limit == static_cast<size_t>(limit))
	{
		if (flag.is_add)
			log_info(client.get_client_fd(), "Channel " + chan_name + " already has a limit of " + flag.param + " users");
		else
			log_info(client.get_client_fd(), "Channel " + chan_name + " already has no user limit");
		return (false);
	}
	users.u_limit = static_cast<size_t>(limit);
	channel->setMode(channel->getMode().invite_only, channel->getMode().topic_restricted, channel->getMode().topic, users, channel->getMode().key);
	if (flag.is_add)
		log_info(client.get_client_fd(), "Channel limit set for " + chan_name + " to " + flag.param + " users");
	else
		log_info(client.get_client_fd(), "Channel limit removed for " + chan_name);
	return (true);
}

bool Server::handle_bmode(Client &client, std::string chan_name, t_modecmd flag)
{
	Channel *channel;

	if (flag.param.empty())
		return (false);
	channel = this->validate_channel_op(client, chan_name);
	if (!channel)
		return (false);
	if (flag.is_add)
	{
		if (!channel->addBanMask(flag.param))
		{
			log_info(client.get_client_fd(), "Invalid ban mask: " + flag.param);
			return (false);
		}
		log_info(client.get_client_fd(), "Ban mask " + flag.param + " added to " + chan_name);
	}
	else
	{
		channel->removeBanMask(flag.param);
		log_info(client.get_client_fd(), "Ban mask removal requested for " + flag.param + " in " + chan_name);
	}
	return (true);
}

bool Server::handle_nmode(Client &client, std::string chan_name, t_modecmd flag)
{
	Channel *channel;

	channel = this->validate_channel_op(client, chan_name);
	if (!channel)
		return (false);
	if (channel->getMode().no_external_msgs == flag.is_add)
	{
		if (flag.is_add)
			log_info(client.get_client_fd(), "External messages are already disabled in " + chan_name);
		else
			log_info(client.get_client_fd(), "External messages are already enabled in " + chan_name);
		return (false);
	}
	channel->setNoExternalMsgs(flag.is_add);
	if (flag.is_add)
		log_info(client.get_client_fd(), "External messages disabled in " + chan_name);
	else
		log_info(client.get_client_fd(), "External messages enabled in " + chan_name);
	return (true);
}

bool Server::execute_mode(Client &client, std::string chan_name, t_modecmd flag)
{
	switch (flag.flag)
	{
		case 'i':
			return (this->handle_imode(client, chan_name, flag));
		case 't':
			return (this->handle_tmode(client, chan_name, flag));
		case 'n':
			return (this->handle_nmode(client, chan_name, flag));
		case 'k':
			return (this->handle_kmode(client, chan_name, flag));
		case 'o':
			return (this->handle_omode(client, chan_name, flag));
		case 'l':
			return (this->handle_lmode(client, chan_name, flag));
		case 'b':
			return (this->handle_bmode(client, chan_name, flag));
		default:
			return (false);
	}
}
