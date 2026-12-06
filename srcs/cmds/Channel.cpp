/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Channel.cpp                                        :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rmedeiro <rmedeiro@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/09 14:50:06 by rmedeiro          #+#    #+#             */
/*   Updated: 2026/12/06 19:20:34 by rmedeiro         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/Client.hpp"
#include "../../includes/Server.hpp"
#include "../../includes/Utils.hpp"

int Server::join_cmd(Client &client, const std::vector<std::string> &params)
{
	std::map<std::string, Channel>::iterator chanit;
	std::map<int, Client *>::iterator 		 it;
	std::vector<std::string> 				 c_names;
	std::vector<std::string> 				 keys;
	std::string 							 chan_name;
	std::string 							 key;
	size_t 									 i;
	int 									 ret;

	if (params.empty() || params[0].empty())
		return (ERR_NEEDMOREPARAMS);
	c_names = ft_split(params[0], ',', true);
	if (params.size() > 1)
		keys = ft_split(params[1], ',', true);
	i = 0;
	while (i < c_names.size())
	{
		chan_name = c_names[i];
		ret = valid_channel_name(chan_name);
		if (ret)
		{
			switch (ret)
			{
				case -1:
					log_info(client.get_client_fd(), "Chan name cannot be empty");
					break ;
				case -2:
					log_info(client.get_client_fd(),
						"Chan name must be between 2 and 50 chars");
					break ;
				case -3:
					log_info(client.get_client_fd(), "Chan must start with # or &");
					break ;
				default:
					log_info(client.get_client_fd(), "Invalid char " + std::string(1, chan_name[ret]) + " in " + chan_name);
			}
			this->send_error(client, ERR_BADCHANMASK, chan_name);
			i++;
			continue ;
		}
		key = "";
		if (i < keys.size())
			key = keys[i];
		chanit = this->_channels.find(irc_lower(chan_name));
		if (chanit == this->_channels.end())
		{
			Channel ch(chan_name, default_mode(), client);
			this->_channels.insert(std::make_pair(irc_lower(chan_name), ch));
			chanit = this->_channels.find(irc_lower(chan_name));
			log_info(client.get_client_fd(), "You created Channel " + chan_name);
		}
		else
		{
			chan_name = chanit->second.getName();
			ret = chanit->second.joinChannel(client, key);
			if (ret != 0)
			{
				if (ret == 1)
					this->send_error(client, ERR_USERONCHANNEL, client.get_nick() + " " + chan_name);
				else if (ret == 2)
					this->send_error(client, ERR_CHANNELISFULL, chan_name);
				else if (ret == 3)
					this->send_error(client, ERR_INVITEONLYCHAN, chan_name);
				else if (ret == 4)
					this->send_error(client, ERR_BADCHANNELKEY, chan_name);
				else if (ret == 5)
					this->send_error(client, ERR_BANNEDFROMCHAN, chan_name);
				i++;
				continue ;
			}
		}
		it = chanit->second.getClients().begin();
		while (it != chanit->second.getClients().end())
		{
			this->send_cmd(client, *it->second, "JOIN " + chan_name);
			it++;
		}
		if (!chanit->second.getMode().topic.empty())
			this->send_reply(client, RPL_TOPIC, chan_name, chanit->second.getMode().topic);
		else
			this->send_reply(client, RPL_NOTOPIC, chan_name, "No topic is set");
		this->send_names(client, chanit->second, chan_name);
		this->send_reply(client, RPL_ENDOFNAMES, chan_name, "");
		i++;
	}
	return (0);
}

int Server::invite_cmd(Client &client, const std::vector<std::string> &params)
{
	std::map<std::string, Channel>::iterator chanit;
	std::map<int, Client>::iterator 		 clienit;

	if (params.size() < 2 || params[0].empty() || params[1].empty())
		return (ERR_NEEDMOREPARAMS);
	clienit = this->reverseClientSearch(params[0]);
	if (clienit == this->_clients.end() || !clienit->second.get_registered() || clienit->second.get_quit())
		return (ERR_NOSUCHNICK);
	chanit = this->_channels.find(irc_lower(params[1]));
	if (chanit == this->_channels.end())
		return (ERR_NOSUCHCHANNEL);
	if (!chanit->second.getClients().count(client.get_client_fd()))
		return (ERR_NOTONCHANNEL);
	if (chanit->second.getClients().count(clienit->first))
		return (ERR_USERONCHANNEL);
	if (chanit->second.getMode().invite_only && !chanit->second.getChannops().count(client.get_client_fd()))
		return (ERR_CHANOPRIVSNEEDED);
	chanit->second.inviteUser(clienit->second);
	this->send_cmd(client, clienit->second, "INVITE " + clienit->second.get_nick() + " :" + chanit->second.getName());
	this->send_reply(client, RPL_INVITING, clienit->second.get_nick() + " " + chanit->second.getName(), "");
	return (0);
}

int Server::topic_cmd(Client &client, const std::vector<std::string> &params)
{
	std::map<std::string, Channel>::iterator chanit;
	std::map<int, Client *>::iterator 		 it;
	std::string 							 msg;
	std::string 							 chan_name;

	if (params.empty() || params[0].empty())
		return (ERR_NEEDMOREPARAMS);
	chanit = this->_channels.find(irc_lower(params[0]));
	if (chanit == this->_channels.end())
		return (ERR_NOSUCHCHANNEL);
	chan_name = chanit->second.getName();
	if (!chanit->second.getClients().count(client.get_client_fd()))
		return (ERR_NOTONCHANNEL);
	if (params.size() < 2)
	{
		if (chanit->second.getMode().topic.empty())
			this->send_reply(client, RPL_NOTOPIC, chan_name, "");
		else
			this->send_reply(client, RPL_TOPIC, chan_name, chanit->second.getMode().topic);
		return (0);
	}
	if (chanit->second.getMode().topic_restricted && !chanit->second.getChannops().count(client.get_client_fd()))
		return (ERR_CHANOPRIVSNEEDED);
	chanit->second.setMode(chanit->second.getMode().invite_only, chanit->second.getMode().topic_restricted, params[1], chanit->second.getMode().users, chanit->second.getMode().key);
	msg = "TOPIC " + chan_name + " :" + chanit->second.getMode().topic;
	it = chanit->second.getClients().begin();
	while (it != chanit->second.getClients().end())
	{
		this->send_cmd(client, *it->second, msg);
		it++;
	}
	log_info(client.get_client_fd(), "The topic changed to: " + chanit->second.getMode().topic);
	return (0);
}

int Server::mode_cmd(Client &client, const std::vector<std::string> &params)
{
	std::map<std::string, Channel>::iterator chanit;
	std::map<int, Client *>::iterator 		 it;
	std::vector<t_modecmd> 					 flags;
	std::string 							 msg;
	std::string 							 chan_name;
	size_t 									 i;
	int 									 ret;
	bool 									 res;
	bool 									 newop;

	if (params.empty() || params[0].empty())
		return (ERR_NEEDMOREPARAMS);
	chanit = this->_channels.find(irc_lower(params[0]));
	if (chanit == this->_channels.end())
		return (ERR_NOSUCHCHANNEL);
	chan_name = chanit->second.getName();
	if (params.size() < 2)
	{
		this->send_channel_modes(client, chanit->second);
		return (0);
	}
	if (!chanit->second.getChannops().count(client.get_client_fd()))
		return (ERR_CHANOPRIVSNEEDED);
	ret = tokenize_mode_flags(params[1], flags, params, 2);
	if (ret == -1)
		return (ERR_UNKNOWNMODE);
	if (ret == -2)
		return (ERR_NEEDMOREPARAMS);
	if (ret != 0)
		return (0);
	i = 0;
	while (i < flags.size())
	{
		if (!chanit->second.getChannops().count(client.get_client_fd()))
			return (ERR_CHANOPRIVSNEEDED);
		newop = false;
		if (flags[i].flag == 'o' && !flags[i].is_add && chanit->second.getChannops().size() == 1)
			newop = true;
		res = false;
		switch (flags[i].flag)
		{
			case 'i':
				res = this->handle_imode(client, chan_name, flags[i]);
				break ;
			case 't':
				res = this->handle_tmode(client, chan_name, flags[i]);
				break ;
			case 'n':
				res = this->handle_nmode(client, chan_name, flags[i]);
				break ;
			case 'k':
				res = this->handle_kmode(client, chan_name, flags[i]);
				break ;
			case 'o':
				res = this->handle_omode(client, chan_name, flags[i]);
				break ;
			case 'l':
				res = this->handle_lmode(client, chan_name, flags[i]);
				break ;
			case 'b':
				res = this->handle_bmode(client, chan_name, flags[i]);
				break ;
			default:
				break ;
		}
		if (res)
		{
			msg = "MODE " + chan_name + " ";
			if (flags[i].is_add)
				msg += "+";
			else
				msg += "-";
			msg += flags[i].flag;
			if (!flags[i].param.empty())
				msg += " " + flags[i].param;
			it = chanit->second.getClients().begin();
			while (it != chanit->second.getClients().end())
			{
				this->send_cmd(client, *it->second, msg);
				it++;
			}
			if (newop && !chanit->second.getChannops().empty())
				this->notify_new_op(chanit->second, *chanit->second.getChannops().begin());
		}
		i++;
	}
	return (0);
}

int Server::part_cmd(Client &client, const std::vector<std::string> &params)
{
	std::map<std::string, Channel>::iterator chanit;
	std::map<int, Client *>::iterator 		 it;
	std::vector<std::string> 				 channels;
	std::string 							 msg;
	size_t 									 i;
	int 									 newchannopFD;

	if (params.empty() || params[0].empty())
		return (ERR_NEEDMOREPARAMS);
	channels = ft_split(params[0], ',');
	if (channels.empty())
		return (ERR_NEEDMOREPARAMS);
	i = 0;
	while (i < channels.size())
	{
		chanit = this->_channels.find(irc_lower(channels[i]));
		if (chanit == this->_channels.end())
			this->send_error(client, ERR_NOSUCHCHANNEL, channels[i]);
		else if (!chanit->second.getClients().count(client.get_client_fd()))
			this->send_error(client, ERR_NOTONCHANNEL, chanit->second.getName());
		else
		{
			msg = "PART " + chanit->second.getName();
			if (params.size() > 1)
				msg += " :" + params[1];
			it = chanit->second.getClients().begin();
			while (it != chanit->second.getClients().end())
			{
				this->send_cmd(client, *it->second, msg);
				it++;
			}
			newchannopFD = chanit->second.leaveChannel(client);
			if (newchannopFD > 0)
				this->notify_new_op(chanit->second, newchannopFD);
			else if (newchannopFD == -1)
				this->_channels.erase(chanit);
		}
		i++;
	}
	return (0);
}

int Server::kick_cmd(Client &client, const std::vector<std::string> &params)
{
	std::map<std::string, Channel>::iterator chanit;
	std::map<int, Client>::iterator 		 clienit;
	std::map<int, Client *>::iterator 		 chan_clienit;
	std::vector<std::string> 				 channels;
	std::vector<std::string> 				 clients;
	std::string 							 msg;
	std::string 							 reason;
	std::string 							 chan_name;
	size_t 									 i;
	size_t 									 j;
	int 									 ret;

	if (params.size() < 2 || params[0].empty() || params[1].empty())
		return (ERR_NEEDMOREPARAMS);
	channels = ft_split(params[0], ',');
	clients = ft_split(params[1], ',');
	if (channels.empty() || clients.empty())
		return (ERR_NEEDMOREPARAMS);
	if (!check_allchans(channels, &client))
		return (0);
	reason = "No reason provided";
	if (params.size() > 2 && !params[2].empty())
		reason = params[2];
	i = 0;
	while (i < channels.size())
	{
		chanit = this->_channels.find(irc_lower(channels[i]));
		if (chanit == this->_channels.end())
		{
			this->send_error(client, ERR_NOSUCHCHANNEL, channels[i]);
			i++;
			continue ;
		}
		chan_name = chanit->second.getName();
		if (!chanit->second.getChannops().count(client.get_client_fd()))
			this->send_error(client, ERR_CHANOPRIVSNEEDED, chan_name);
		else
		{
			j = 0;
			while (j < clients.size())
			{
				clienit = this->reverseClientSearch(clients[j]);
				if (clienit == this->_clients.end() || !clienit->second.get_registered() || clienit->second.get_quit())
					this->send_error(client, ERR_NOSUCHNICK, clients[j]);
				else if (!chanit->second.getClients().count(clienit->first))
					this->send_error(client, ERR_USERNOTINCHANNEL, clienit->second.get_nick() + " " + chan_name);
				else
				{
					msg = "KICK " + chan_name + " " + clienit->second.get_nick() + " :" + reason;
					chan_clienit = chanit->second.getClients().begin();
					while (chan_clienit != chanit->second.getClients().end())
					{
						this->send_cmd(client, *chan_clienit->second, msg);
						chan_clienit++;
					}
					ret = chanit->second.leaveChannel(clienit->second);
					if (ret == -1)
					{
						this->_channels.erase(chanit);
						break ;
					}
					if (ret > 0)
						this->notify_new_op(chanit->second, ret);
					if (!chanit->second.getChannops().count(client.get_client_fd()))
						break ;
				}
				j++;
			}
		}
		i++;
	}
	return (0);
}

int Server::names_cmd(Client &client, const std::vector<std::string> &params)
{
	std::map<std::string, Channel>::iterator it;
	std::vector<std::string> 				 channels;
	size_t 									 i;

	if (params.empty())
	{
		if (this->_channels.empty())
			log_info(client.get_client_fd(), "There are no channels available");
		else
		{
			it = this->_channels.begin();
			while (it != this->_channels.end())
			{
				this->send_names(client, it->second, it->second.getName());
				it++;
			}
		}
		this->send_reply(client, RPL_ENDOFNAMES, "*", "");
		return (0);
	}
	channels = ft_split(params[0], ',');
	i = 0;
	while (i < channels.size())
	{
		it = this->_channels.find(irc_lower(channels[i]));
		if (it != this->_channels.end())
		{
			this->send_names(client, it->second, it->second.getName());
			this->send_reply(client, RPL_ENDOFNAMES, it->second.getName(), "");
		}
		else
			this->send_reply(client, RPL_ENDOFNAMES, channels[i], "");
		i++;
	}
	return (0);
}
