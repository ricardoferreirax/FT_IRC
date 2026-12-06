/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Privmsg.cpp                                        :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rmedeiro <rmedeiro@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/08 21:20:32 by rmedeiro          #+#    #+#             */
/*   Updated: 2026/12/06 19:53:22 by rmedeiro         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/Server.hpp"
#include "../../includes/Client.hpp"
#include "../../includes/Utils.hpp"

int Server::privmsg_cmd(Client &client, const std::vector<std::string> &params)
{
	std::map<std::string, Channel>::iterator chanit;
	std::map<int, Client *>::iterator 		 clienit;
	std::map<int, Client>::iterator 		 it;
	std::vector<std::string> 				 targets;
	std::set<std::string> 					 processed;
	std::string 							 target;
	std::string 							 msg;
	Bot 									*bot;
	size_t 									 i;

	if (params.empty() || params[0].empty())
		return (ERR_NORECIPIENT);
	if (params.size() < 2 || params[1].empty())
		return (ERR_NOTEXTTOSEND);
	targets = ft_split(params[0], ',');
	msg = params[1];
	i = 0;
	while (i < targets.size())
	{
		target = targets[i++];
		if (target.empty() || !processed.insert(irc_lower(target)).second)
			continue ;
		bot = this->findBot(target);
		if (bot)
		{
			try
			{
				if (!bot->start_request(client, "", msg))
					this->send_notice(client, bot->getName() + " is unavailable");
			}
			catch (const std::exception &e)
			{
				std::cerr << bot->getName() << ": " << e.what() << std::endl;
				this->send_notice(client, bot->getName() + " is unavailable");
			}
			continue ;
		}
		it = this->_clients.begin();
		while (it != this->_clients.end())
		{
			if (it->second.get_registered() && !it->second.get_quit() && same_nick(it->second.get_nick(), target))
				break ;
			it++;
		}
		if (it != this->_clients.end())
		{
			this->send_cmd(client, it->second, "PRIVMSG " + it->second.get_nick() + " :" + msg);
			if (it->second.is_away())
				this->send_reply(client, RPL_AWAY, it->second.get_nick(), it->second.get_away_msg());
			continue ;
		}
		chanit = this->_channels.find(irc_lower(target));
		if (chanit == this->_channels.end())
		{
			this->send_error(client, ERR_NOSUCHNICK, target);
			continue ;
		}
		if (chanit->second.getMode().no_external_msgs && !chanit->second.getClients().count(client.get_client_fd()))
		{
			this->send_error(client, ERR_CANNOTSENDTOCHAN, chanit->second.getName());
			continue ;
		}
		if (chanit->second.PAC_check(client))
		{
			log_info(client.get_client_fd(), client.get_nick() + " is banned from channel " + chanit->second.getName());
			this->send_error(client, ERR_CANNOTSENDTOCHAN, chanit->second.getName());
			continue ;
		}
		clienit = chanit->second.getClients().begin();
		while (clienit != chanit->second.getClients().end())
		{
			if (clienit->first != client.get_client_fd())
				this->send_cmd(client, *clienit->second, "PRIVMSG " + chanit->second.getName() + " :" + msg);
			clienit++;
		}
	}
	if (processed.empty())
		return (ERR_NORECIPIENT);
	return (0);
}
