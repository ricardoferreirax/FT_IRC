/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   SendMessages.cpp                                   :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rmedeiro <rmedeiro@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/27 21:53:54 by rmedeiro          #+#    #+#             */
/*   Updated: 2026/12/07 11:28:10 by rmedeiro         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/Server.hpp"
#include "../includes/Client.hpp"
#include "../includes/Utils.hpp"

void Server::send_cmd(Client &sender, Client &receiver, const std::string &msg)
{
	std::string message;

	message = ":" + sender.get_nick() + "!" + sender.get_user() + "@" + sender.get_host_ip() + " " + msg;
	buffer_msg(receiver, message, this->_epoll_fd);
}

void Server::send_reply(Client &client, int reply, const std::string &param, const std::string &text)
{
	std::map<int, std::string>::iterator it;
	std::map<int, std::string> 			 replies;
	std::string 						 nick;

	nick = client.get_nick();
	if (nick.empty())
		nick = "*";
	replies[RPL_WELCOME] = "001 " + nick + " :" + text;
	replies[RPL_YOURHOST] = "002 " + nick + " :" + text;
	replies[RPL_CREATED] = "003 " + nick + " :" + text;
	replies[RPL_MYINFO] = "004 " + nick + " " + param;
	replies[RPL_AWAY] = "301 " + nick + " " + param + " :" + text;
	replies[RPL_UNAWAY] = "305 " + nick + " :You are no longer marked as being away";
	replies[RPL_NOWAWAY] = "306 " + nick + " :You have been marked as being away";
	replies[RPL_ENDOFWHO] = "315 " + nick + " " + param + " :End of /WHO list";
	replies[RPL_WHOISUSER] = "311 " + nick + " " + param + " " + text;
	replies[RPL_WHOISSERVER] = "312 " + nick + " " + param + " " + text;
	replies[RPL_WHOISOPERATOR] = "313 " + nick + " " + param + " :is an IRC operator";
	replies[RPL_WHOWASUSER] = "314 " + nick + " " + param + " " + text;
	replies[RPL_ENDOFWHOIS] = "318 " + nick + " " + param + " :End of /WHOIS list";
	replies[RPL_WHOISCHANNELS] = "319 " + nick + " " + param + " :" + text;
	replies[RPL_CHANNELMODEIS] = "324 " + nick + " " + param;
	replies[RPL_NOTOPIC] = "331 " + nick + " " + param + " :No topic is set";
	replies[RPL_TOPIC] = "332 " + nick + " " + param + " :" + text;
	replies[RPL_INVITING] = "341 " + nick + " " + param;
	replies[RPL_WHOREPLY] = "352 " + nick + " " + param + " :" + text;
	replies[RPL_NAMREPLY] = "353 " + nick + " " + param + " :" + text;
	replies[RPL_ENDOFNAMES] = "366 " + nick + " " + param + " :End of /NAMES list";
	replies[RPL_BANLIST] = "367 " + nick + " " + param + " :" + text;
	replies[RPL_ENDOFBANLIST] = "368 " + nick + " " + param + " :End of /BAN list";
	replies[RPL_ENDOFWHOWAS] = "369 " + nick + " " + param + " :End of /WHOWAS list";
	replies[RPL_YOUREOPER] = "381 " + nick + " :You are now an IRC operator";
	replies[RPL_ENDOFBOTS] = "666 " + nick + " " + param + " :End of /BOTLIST list";
	replies[RPL_HELPSTART] = "704 " + nick + " " + param + " :" + text;
	replies[RPL_HELPTXT] = "705 " + nick + " " + param + " :" + text;
	replies[RPL_ENDOFHELP] = "706 " + nick + " " + param + " :" + text;
	it = replies.find(reply);
	if (it == replies.end())
		return ;
	buffer_msg(client, ":" + this->_name + " " + it->second, this->_epoll_fd);
}

void Server::send_error(Client &client, int error, const std::string &param)
{
	std::map<int, std::string>::iterator it;
	std::map<int, std::string> 			 errors;
	std::string 			   			 nick;

	nick = client.get_nick();
	if (nick.empty())
		nick = "*";
	errors[ERR_NOSUCHNICK] = "401 " + nick + " " + param + " :No such nick/channel";
	errors[ERR_NOSUCHCHANNEL] = "403 " + nick + " " + param + " :No such channel";
	errors[ERR_CANNOTSENDTOCHAN] = "404 " + nick + " " + param + " :Cannot send to channel";
	errors[ERR_WASNOSUCHNICK] = "406 " + nick + " " + param + " :There was no such nickname";
	errors[ERR_NOORIGIN] = "409 " + nick + " :No origin specified";
	errors[ERR_NORECIPIENT] = "411 " + nick + " :No recipient given (" + param + ")";
	errors[ERR_NOTEXTTOSEND] = "412 " + nick + " :No text to send";
	errors[ERR_UNKNOWNCOMMAND] = "421 " + nick + " " + param + " :Unknown command";
	errors[ERR_NONICKNAMEGIVEN] = "431 " + nick + " :No nickname given";
	errors[ERR_ERRONEOUSNICKNAME] = "432 " + nick + " " + param + " :Erroneous nickname";
	errors[ERR_NICKNAMEINUSE] = "433 " + nick + " " + param + " :Nickname is already in use";
	errors[ERR_USERNOTINCHANNEL] = "441 " + nick + " " + param + " :They aren't on that channel";
	errors[ERR_NOTONCHANNEL] = "442 " + nick + " " + param + " :You're not on that channel";
	errors[ERR_USERONCHANNEL] = "443 " + nick + " " + param + " :is already on channel";
	errors[ERR_NOTREGISTERED] = "451 " + nick + " :You have not registered";
	errors[ERR_NEEDMOREPARAMS] = "461 " + nick + " " + param + " :Not enough parameters";
	errors[ERR_ALREADYREGISTRED] = "462 " + nick + " :You may not reregister";
	errors[ERR_PASSWDMISMATCH] = "464 " + nick + " :Password incorrect";
	errors[ERR_KEYSET] = "467 " + nick + " " + param + " :Channel key already set";
	errors[ERR_CHANNELISFULL] = "471 " + nick + " " + param + " :Cannot join channel (+l)";
	errors[ERR_UNKNOWNMODE] = "472 " + nick + " " + param + " :is unknown mode char to me";
	errors[ERR_INVITEONLYCHAN] = "473 " + nick + " " + param + " :Cannot join channel (+i)";
	errors[ERR_BANNEDFROMCHAN] = "474 " + nick + " " + param + " :Cannot join channel (+b)";
	errors[ERR_BADCHANNELKEY] = "475 " + nick + " " + param + " :Cannot join channel (+k)";
	errors[ERR_BADCHANMASK] = "476 " + nick + " " + param + " :Bad Channel Mask";
	errors[ERR_NOPRIVILEGES] = "481 " + nick + " :Permission Denied- You're not an IRC operator";
	errors[ERR_CHANOPRIVSNEEDED] = "482 " + nick + " " + param + " :You're not channel operator";
	errors[ERR_NOOPERHOST] = "491 " + nick + " :No O-lines for your host";
	errors[ERR_HELPNOTFOUND] = "524 " + nick + " " + param + " :Help topic not found";
	errors[ERR_PASSREQUIRED] = "601 " + nick + " :Password must be accepted before nickname";
	errors[ERR_INVALIDUSERMODE] = "604 " + nick + " :Invalid USER mode: only numbers are allowed";
	it = errors.find(error);
	if (it == errors.end())
		return ;
	buffer_msg(client, ":" + this->_name + " " + it->second, this->_epoll_fd);
}

void Server::send_notice(Client &client, const std::string &text)
{
	std::string nick;
	std::string prefix;
	std::string content;
	size_t 		max_size;

	if (client.get_quit())
		return ;
	nick = client.get_nick();
	if (nick.empty())
		nick = "*";
	prefix = ":" + this->_name + " NOTICE " + nick + " :";
	if (prefix.size() >= 510)
		return ;
	max_size = 510 - prefix.size();
	content = text;
	for (size_t i = 0; i < content.size(); i++)
	{
		if (content[i] == '\r' || content[i] == '\n' || content[i] == '\0')
			content[i] = ' ';
	}
	if (content.empty())
		buffer_msg(client, prefix, this->_epoll_fd);
	for (size_t i = 0; i < content.size(); i += max_size)
		buffer_msg(client, prefix + content.substr(i, max_size), this->_epoll_fd);
}

void Server::send_names(Client &client, Channel &channel, const std::string &chan_name)
{
	std::map<int, Client *>::iterator it;
	std::string						  names;
	std::string						  nick;
	std::string						  prefix;
	std::string						  client_nick;
	size_t 							  max_size;

	client_nick = client.get_nick();
	if (client_nick.empty())
		client_nick = "*";
	prefix = ":" + this->_name + " 353 " + client_nick + " = " + chan_name + " :";
	if (prefix.size() >= 510)
		return ;
	max_size = 510 - prefix.size();
	it = channel.getClients().begin();
	while (it != channel.getClients().end())
	{
		nick = it->second->get_nick();
		if (channel.getChannops().find(it->first) != channel.getChannops().end())
			nick = "@" + nick;
		if (nick.size() > max_size)
		{
			it++;
			continue ;
		}
		if (!names.empty() && names.size() + 1 + nick.size() > max_size)
		{
			this->send_reply(client, RPL_NAMREPLY, "= " + chan_name, names);
			names.clear();
		}
		if (!names.empty())
			names += " ";
		names += nick;
		it++;
	}
	this->send_reply(client, RPL_NAMREPLY, "= " + chan_name, names);
}

// notifies registered clients sharing channel with leaving client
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

void Server::notify_new_op(Channel &channel, int fd)
{
	std::map<int, Client *>::iterator it;
	std::map<int, Client>::iterator   newop;
	std::string 					  msg;

	newop = this->_clients.find(fd);
	if (newop == this->_clients.end())
		return ;
	msg = ":" + this->_name + " MODE " + channel.getName() + " +o "
		+ newop->second.get_nick();
	it = channel.getClients().begin();
	while (it != channel.getClients().end())
	{
		buffer_msg(*it->second, msg, this->_epoll_fd);
		it++;
	}
}

void Server::send_channel_modes(Client &client, Channel &channel)
{
	std::ostringstream limit;
	std::string 	   modes;
	std::string 	   args;

	modes = "+";
	if (channel.getMode().invite_only)
		modes += "i";
	if (channel.getMode().topic_restricted)
		modes += "t";
	if (channel.getMode().no_external_msgs)
		modes += "n";
	if (!channel.getMode().key.empty())
	{
		modes += "k";
		args += " " + channel.getMode().key;
	}
	if (channel.getMode().users.u_limit > 0)
	{
		modes += "l";
		limit << channel.getMode().users.u_limit;
		args += " " + limit.str();
	}
	this->send_reply(client, RPL_CHANNELMODEIS, channel.getName() + " " + modes + args, "");
}

void Server::broadcast_mode(Client &client, Channel &channel, t_modecmd flag)
{
	std::map<int, Client *>::iterator it;
	std::string 					  msg;

	msg = "MODE " + channel.getName() + " ";
	if (flag.is_add)
		msg += "+";
	else
		msg += "-";
	msg += flag.flag;
	if (!flag.param.empty())
		msg += " " + flag.param;
	it = channel.getClients().begin();
	while (it != channel.getClients().end())
	{
		this->send_cmd(client, *it->second, msg);
		it++;
	}
}

void Server::send_banlist(Client &client, Channel &channel)
{
	std::vector<t_banmask> bans;
	std::string 		   mask;
	std::string 		   chan_name;
	size_t 				   i;

	bans = channel.getBanmask();
	chan_name = channel.getName();
	i = 0;
	while (i < bans.size())
	{
		mask = bans[i].nick + "!" + bans[i].user + "@" + bans[i].host;
		this->send_reply(client, RPL_BANLIST, chan_name, mask);
		i++;
	}
	this->send_reply(client, RPL_ENDOFBANLIST, chan_name, "");
}
