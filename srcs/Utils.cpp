/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Utils.cpp                                          :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rmedeiro <rmedeiro@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/06 17:01:42 by rmedeiro          #+#    #+#             */
/*   Updated: 2026/12/07 13:55:38 by rmedeiro         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../includes/Utils.hpp"
#include "../includes/Server.hpp"

t_cmode	default_mode(void)
{
	t_cmode	def;

	def.invite_only = false;
	def.topic_restricted = false;
	def.no_external_msgs = true;
	def.topic = "";
	def.users.u_count = 1;
	def.users.u_limit = 0;
	def.key = "";
	return (def);
}

bool	convertToInt(const std::string &str, int &res)
{
	size_t i;
	int    digit;
	int    value;

	if (str.empty())
		return (false);
	i = 0;
	value = 0;
	while (i < str.size())
	{
		if (str[i] < '0' || str[i] > '9')
			return (false);
		digit = str[i] - '0';
		if (value > (INT_MAX - digit) / 10)
			return (false);
		value = value * 10 + digit;
		i++;
	}
	res = value;
	return (true);
}

int	validate_port(const std::string &port)
{
	int	value;

	if (port.empty() || port.size() > 5)
		throw std::runtime_error("IRC: invalid port!");
	for (size_t i = 0; i < port.size(); i++)
	{
		if (port[i] < '0' || port[i] > '9')
			throw std::runtime_error("IRC: port must contain only numbers!");
	}
	value = std::atoi(port.c_str());
	if (value < 1024 || value > 65535)
		throw std::runtime_error("IRC: port must be between 1024 and 65535!");
	return (value);
}

std::string str_lower(std::string src)
{
	std::string lower;
	size_t 		i;

	lower = src;
	i = 0;
	while (i < src.size())
	{
		lower[i] = std::tolower(static_cast<unsigned char>(src[i]));
		i++;
	}
	return (lower);
}

std::string irc_lower(std::string src)
{
	size_t i;

	i = 0;
	while (i < src.size())
	{
		if (src[i] >= 'A' && src[i] <= 'Z')
			src[i] = src[i] + ('a' - 'A');
		else if (src[i] == '[')
			src[i] = '{';
		else if (src[i] == ']')
			src[i] = '}';
		else if (src[i] == '\\')
			src[i] = '|';
		i++;
	}
	return (src);
}

bool	same_nick(const std::string &nick1, const std::string &nick2)
{
	return (irc_lower(nick1) == irc_lower(nick2));
}

static bool	is_nick_special(char c)
{
	if (c == '[' || c == ']' || c == '\\' || c == '`' || c == '_' 
		|| c == '^' || c == '{' || c == '|' || c == '}')
		return (true);
	return (false);
}

bool	is_valid_nick(const std::string &nick)
{
	size_t i;

	if (nick.empty() || nick.size() > 9)
		return (false);
	if (!std::isalpha(static_cast<unsigned char>(nick[0]))
		&& !is_nick_special(nick[0]))
		return (false);
	i = 1;
	while (i < nick.size())
	{
		if (!std::isalnum(static_cast<unsigned char>(nick[i]))
			&& !is_nick_special(nick[i]) && nick[i] != '-')
			return (false);
		i++;
	}
	return (true);
}

int	valid_channel_name(const std::string &name)
{
	size_t i;

	if (name.empty())
		return (-1);
	if (name.size() < 2 || name.size() > 50)
		return (-2);
	if (name[0] != '#' && name[0] != '&')
		return (-3);
	i = 1;
	while (i < name.size())
	{
		if (name[i] == ' ' || name[i] == '\t' || name[i] == ',' || name[i] == '\r' 
			|| name[i] == '\n' || name[i] == '\0' || name[i] == '\a')
			return (i);
		i++;
	}
	return (0);
}

bool	is_valid_mode_param(const std::string &param)
{
	size_t i;

	if (param.empty() || param[0] == ':')
		return (false);
	i = 0;
	while (i < param.size())
	{
		if (param[i] == ' ' || param[i] == '\t' || param[i] == '\r' || param[i] == '\n' 
			|| param[i] == '\0')
			return (false);
		i++;
	}
	return (true);
}

bool	is_valid_user_mode(const std::string &mode)
{
	if (mode.empty())
		return (false);
	for (size_t i = 0; i < mode.size(); i++)
	{
		if (mode[i] < '0' || mode[i] > '9')
			return (false);
	}
	return (true);
}

void	buffer_msg(Client &client, std::string msg, int epoll_fd)
{
	epoll_event event;
	size_t 		pos;
	int 		fd;

	if (client.get_quit())
		return ; // dont send msgs to clients that have quit
	if (msg.size() > 510)
	{
		pos = msg.find(" :");
		if (pos == std::string::npos || pos + 2 > 510)
			return ;
		msg.resize(510);
	}
	fd = client.get_client_fd();
	client.get_send_buffer() += msg + "\r\n";
	event.events = EPOLLIN | EPOLLOUT;
	event.data.fd = fd;
	if (epoll_ctl(epoll_fd, EPOLL_CTL_MOD, fd, &event) < 0)
		throw std::runtime_error("IRC: epoll_ctl() failed.");
}

// parses an msg into a cmd and its params, rejects msgs containing NULL, CR or LF characters.
void	parse_msg(const std::string &msg, std::string &cmd, std::vector<std::string> &params)
{
	std::string trailing;
	std::string remaining;
	size_t 		space;
	size_t 		i;

	params.clear();
	cmd.clear();
	if (msg.empty())
		return ;
	if (msg.find('\0') != std::string::npos || msg.find('\r') != std::string::npos || msg.find('\n') != std::string::npos)
		return ;
	space = msg.find(' ');
	cmd = msg.substr(0, space);
	i = 0;
	while (i < cmd.size())
	{
		cmd[i] = std::toupper(static_cast<unsigned char>(cmd[i]));
		i++;
	}
	if (space == std::string::npos)
		return ;
	remaining = msg.substr(space + 1);
	while (!remaining.empty())
	{
		while (!remaining.empty() && remaining[0] == ' ')
			remaining.erase(0, 1);
		if (remaining.empty())
			break ;
		if (remaining[0] == ':' || params.size() == 14)
		{
			trailing = remaining;
			if (trailing[0] == ':')
				trailing.erase(0, 1);
			params.push_back(trailing);
			break ;
		}
		space = remaining.find(' ');
		if (space == std::string::npos)
		{
			params.push_back(remaining);
			break ;
		}
		params.push_back(remaining.substr(0, space));
		remaining.erase(0, space + 1);
	}
}

std::vector<std::string> ft_split(const std::string &s, char delim, bool keep_empty)
{
	std::vector<std::string> result;
	std::stringstream 		 ss(s);
	std::string 			 item;

	while (getline(ss, item, delim))
	{
		if (item.empty() && !keep_empty)
			continue ;
		result.push_back(item);
	}
	if (keep_empty && !s.empty() && s[s.size() - 1] == delim)
		result.push_back("");
	return (result);
}

std::string generateRandomString(int length)
{
	const std::string chars = "abcdefghijklmnopqrstuvwxyz0123456789";
	std::string random_string = "";
	int	index;
	
	for (int i = 0; i < length; ++i)
	{
		index = rand() % chars.size();
		random_string += chars[index];
	}
	return (random_string);
}

bool match_ban(Client &client, t_banmask ban)
{
	if(!ban.valid)
		return false;
	return (match_wildcard(ban.host, client.get_host_ip()) && match_wildcard(ban.user, client.get_user()) && match_wildcard(ban.nick, client.get_nick()));
}

t_banmask	parseBanMask(std::string banmask)
{
	std::string::size_type exclamationPoint;
	std::string::size_type arrobaPos;
	std::string 		   remainer;
	std::string 		   nick;
	std::string 		   user;
	std::string 		   host;
	t_banmask 			   PAC_ban;

	PAC_ban.valid = false;
	nick = "*";
	user = "*";
	host = "*";
	exclamationPoint = banmask.find("!");
	if (exclamationPoint != banmask.npos)
	{
		nick = banmask.substr(0, exclamationPoint);
		remainer = banmask.substr(exclamationPoint + 1);
		if (nick.empty())
			return (PAC_ban);
		arrobaPos = remainer.find("@");
		if (arrobaPos == remainer.npos)
			return (PAC_ban);
		user = remainer.substr(0, arrobaPos);
		host = remainer.substr(arrobaPos + 1);
		if (user.empty() || host.empty())
			return (PAC_ban);
	}
	else
	{
		arrobaPos = banmask.find("@");
		if (arrobaPos != banmask.npos)
		{
			user = banmask.substr(0, arrobaPos);
			host = banmask.substr(arrobaPos + 1);
			if (user.empty() || host.empty())
				return (PAC_ban);
		}
		else
		{
			if (banmask.empty())
				return (PAC_ban);
			nick = banmask;
		}
	}
	PAC_ban.nick = irc_lower(nick);
	PAC_ban.user = irc_lower(user);
	PAC_ban.host = irc_lower(host);
	PAC_ban.valid = true;
	return (PAC_ban);
}

std::string get_error_param(const std::string &cmd, int error, const std::vector<std::string> &params)
{
	if (params.empty())
		return (cmd);
	if (cmd == "INVITE")
	{
		if (error == ERR_USERONCHANNEL && params.size() > 1)
			return (params[0] + " " + params[1]); // send error w/ target and channel as param
		if ((error == ERR_NOSUCHCHANNEL || error == ERR_NOTONCHANNEL || error == ERR_CHANOPRIVSNEEDED) && params.size() > 1)
			return (params[1]); // send error w/ channel as param
	}
	if (cmd == "KICK")
	{
		if (error == ERR_NOSUCHNICK && params.size() > 1)
			return (params[1]); // send error w/ nick as param
		if (error == ERR_USERNOTINCHANNEL && params.size() > 1)
			return (params[1] + " " + params[0]); // send error w/ target and channel as param
	}
	if (error == ERR_NOSUCHNICK || error == ERR_NICKNAMEINUSE || error == ERR_ERRONEOUSNICKNAME)
		return (params[0]); // send error w/ nick as param
	if (cmd == "JOIN" || cmd == "MODE" || cmd == "PART" || cmd == "TOPIC" || cmd == "KICK")
	{
		if (error == ERR_NOSUCHCHANNEL || error == ERR_NOTONCHANNEL || error == ERR_CHANOPRIVSNEEDED || error == ERR_INVITEONLYCHAN
			|| error == ERR_BADCHANNELKEY || error == ERR_CHANNELISFULL || error == ERR_BADCHANMASK || error == ERR_BANNEDFROMCHAN)
			return (params[0]); // send error w/ channel as param
	}
	if (cmd == "HELP" && error == ERR_HELPNOTFOUND)
		return (params[0]); // send error w/ help topic as param
	return (cmd); // send cmd as param
}

void	log_tcp(log_type type, int fd, ssize_t bytes, const std::string &data)
{
	bool	nl;
	bool	started;
	
	if (type == TCP_RECEIVE)
		std::cout << "\n\033[1;32m[Client " << fd << " -> Server]  Recv\033[0m   <<   ";
	else if (type == TCP_SEND)
		std::cout << "\033[1;34m[Server -> Client " << fd << "]  Send\033[0m   >>   ";
	else
		return ;
	nl = false;
	started = false;
	for (size_t i = 0; i < data.size(); i++)
	{
		if (data[i] == '\r')
			continue ;
		if (data[i] == '\n')
		{
			if (started)
				nl = true;
			continue ;
		}
		if (nl)
		{
			std::cout << "\n                                  ";
			nl = false;
		}
		std::cout << data[i];
		started = true;
	}
	std::cout << " \033[90m(" << bytes << "B)\033[0m\n";
}

void	log_info(int fd, const std::string &msg)
{
	std::cout << "\033[1;33m[Server -> Client " << fd << "]  Info\033[0m   >>   " << msg << std::endl;
}

bool	match_wildcard(std::string pattern, std::string match, size_t pi, size_t mi)
{
	pattern = irc_lower(pattern);
	match = irc_lower(match);
	if (pi == pattern.size())
		return (mi == match.size());
	if (pattern[pi] == '*')
	{
		if (match_wildcard(pattern, match, pi + 1, mi))
			return (true);
		if (mi < match.size() && match_wildcard(pattern, match, pi, mi + 1))
			return (true);
		return (false);
	}
	if (mi == match.size())
		return (false);
	if (pattern[pi] == '?' || match[mi] == pattern[pi])
		return (match_wildcard(pattern, match, pi + 1, mi + 1));
	return (false);
}
