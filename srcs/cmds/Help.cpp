/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Help.cpp                                           :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rmedeiro <rmedeiro@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/08 21:20:43 by rmedeiro          #+#    #+#             */
/*   Updated: 2026/12/06 22:12:51 by rmedeiro         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/Server.hpp"
#include "../../includes/Client.hpp"
#include "../../includes/Utils.hpp"

bool Server::help_topics(Client &client, const std::string &cmd)
{
	std::vector<std::string> lines;
	std::string 			 topic;
	std::string 			 title;
	size_t 					 i;

	if (cmd.empty())
	{
		topic = "*";
		title = "** Help System **";
		lines.push_back("Welcome to the IRC server help system.");
		lines.push_back("");
		lines.push_back("HELP CMDS      - List available commands.");
		lines.push_back("HELP MODES     - List available channel modes.");
		lines.push_back("HELP <command> - Display command information.");
		lines.push_back("");
		lines.push_back("** Command Syntax **");
		lines.push_back("<parameter> - Required parameter.");
		lines.push_back("[parameter] - Optional parameter.");
		lines.push_back("{parameter} - Zero or more repetitions.");
		lines.push_back("    a|b     - Choose one of the alternatives.");
		lines.push_back(":parameter  - Final parameter, which may contain spaces.");
		lines.push_back("");
		lines.push_back("Do not type the notation delimiters <>, [] or {}.");
		lines.push_back("Use : before a final parameter containing spaces.");
	}
	else if (cmd == "MODES")
	{
		topic = cmd;
		title = "** Available Channel Modes **";
		lines.push_back("Syntax: MODE <channel> [<modes> [<modeparams>]]");
		lines.push_back("Use + to enable and - to disable modes.");
		lines.push_back("Only channel operators can modify channel modes.");
		lines.push_back("Use MODE <channel> to view the current channel modes.");
		lines.push_back("");
		lines.push_back("Examples:");
		lines.push_back("MODE #channel +it/-it          - Enable/Disable invite-only and topic restriction.");
		lines.push_back("MODE #channel +i+t/-i-t        - Enable/Disable both modes using separate +/- signs.");
		lines.push_back("MODE #channel -i+t/+it-n       - Disable invite-only and topic and disable n.");
		lines.push_back("MODE #channel +kl secret 10    - Set the channel key to secret and the user limit to 10.");
		lines.push_back("MODE #channel +oo nick1 nick2  - Grant operator privileges to nick1 and nick2.");
		lines.push_back("MODE #channel +o-o nick1 nick2 - Grant operator privileges to nick1 and revoke them from nick2.");
		lines.push_back("MODE #channel -k+l 20 - Remove the channel key and set the user limit to 20.");
		lines.push_back("");
		lines.push_back("** Channel Ban List **");
		lines.push_back("Use MODE <channel> +b without a mask to view the ban list.");
		lines.push_back("");
		lines.push_back("** Ban Mask Syntax **");
		lines.push_back("<nickname>!<username>@<hostname>");
		lines.push_back("* matches zero or more characters.");
		lines.push_back("? matches exactly one character.");
		lines.push_back("");
		lines.push_back("Examples:");
		lines.push_back("nick!*@*       - Match the nickname Pedro.");
		lines.push_back("*!nick@*       - Match the username pedro.");
		lines.push_back("*!*@localhost   - Match users connecting from localhost.");
		lines.push_back("");
		lines.push_back("Banned users cannot join or send messages to the channel.");
		lines.push_back("Banning a user does not automatically kick them.");
		lines.push_back("Use KICK to remove a banned user from the channel.");
		lines.push_back("");
	}
	else
		return (false);
	this->send_reply(client, RPL_HELPSTART, topic, title);
	i = 0;
	while (i < lines.size())
	{
		this->send_reply(client, RPL_HELPTXT, topic, lines[i]);
		i++;
	}
	this->send_reply(client, RPL_ENDOFHELP, topic, "End of help.");
	return (true);
}

int Server::help_cmd(Client &client, const std::vector<std::string> &params)
{
	std::map<std::string, std::string>::iterator it;
	std::map<std::string, std::string> 			 descripts;
	std::map<std::string, std::string> 			 parameters;
	std::string 								 cmd;
	size_t 										 i;

	if (!params.empty())
		cmd = params[0];
	i = 0;
	while (i < cmd.size())
	{
		cmd[i] = std::toupper(static_cast<unsigned char>(cmd[i]));
		i++;
	}
	if (this->help_topics(client, cmd))
		return (0);
	descripts["PASS"] = "Authenticate with the server using a password.";
	parameters["PASS"] = "<password>";
	descripts["NICK"] = "Set or change your nickname. Nicknames are case-insensitive.";
	parameters["NICK"] = "<nickname>";
	descripts["USER"] = "Provide your username and real name to complete registration.";
	parameters["USER"] = "<username> <mode> <unused> :<realname>";
	descripts["FAST"] = "Quickly register with automatically generated user information.";
	parameters["FAST"] = "";
	descripts["JOIN"] = "Join one or more channels. Creates a channel if it does not exist.";
	parameters["JOIN"] = "<channel>{,<channel>} [<key>{,<key>}]";
	descripts["INVITE"] = "Invite another user to join a channel.";
	parameters["INVITE"] = "<nickname> <channel>";
	descripts["TOPIC"] = "View, set or clear a channel topic.Use an empty trailing parameter to clear it.";
	parameters["TOPIC"] = "<channel> [:<topic>]";
	descripts["MODE"] = "View or modify channel modes. Use HELP MODES for more information.";
	parameters["MODE"] = "<channel> [<modes> [<modeparams>]]";
	descripts["PART"] = "Leave one or more channels without disconnecting from the server.";
	parameters["PART"] = "<channel>{,<channel>} [:<message>]";
	descripts["KICK"] = "Remove users from channels. Only channel operators can use this command.";
	parameters["KICK"] = "<channel>{,<channel>} <nickname>{,<nickname>} [:<reason>]";
	descripts["NAMES"] = "List users in one or more channels. Without parameters, list users in all channels.";
	parameters["NAMES"] = "[<channel>{,<channel>}]";
	descripts["PRIVMSG"] = "Send a message to one or more users, channels or AI bots.";
	parameters["PRIVMSG"] = "<nickname|channel|bot>{,<nickname|channel|bot>} :<message>";
	descripts["WHO"] = "List users matching a nickname, channel or wildcard mask.Use o to list IRC operators only.";
	parameters["WHO"] = "[<mask> [o]]";
	descripts["WHOIS"] = "Display detailed information about one or more users.";
	parameters["WHOIS"] = "<nickname>{,<nickname>}";
	descripts["HELP"] = "Display the help system, available commands, channel modes or specific command information.";
	parameters["HELP"] = "[<command|CMDS|MODES>]";
	descripts["AWAY"] = "Set an absence message. Use AWAY without a message to remove your away status.";
	parameters["AWAY"] = "[:<message>]";
	descripts["OPER"] = "Authenticate as an IRC operator to obtain server administration privileges.";
	parameters["OPER"] = "<username> <password>";
	descripts["RESTART"] = "Restart the server and disconnect all clients. Requires IRC operator privileges.";
	parameters["RESTART"] = "";
	descripts["KILL"] = "Disconnect a user with a reason. Requires IRC operator privileges.";
	parameters["KILL"] = "<nickname> :<reason>";
	descripts["PING"] = "Check whether the connection is active. The server responds with PONG.";
	parameters["PING"] = "<token>";
	descripts["QUIT"] = "Disconnect from the server with an optional reason.";
	parameters["QUIT"] = "[:<reason>]";
	descripts["BOTADD"] = "Add an AI bot to the server.";
	parameters["BOTADD"] = "<botname>";
	descripts["BOTDEL"] = "Remove an AI bot from the server.";
	parameters["BOTDEL"] = "<botname>";
	descripts["BOTLIST"] = "List all available AI bots.";
	parameters["BOTLIST"] = "";
	if (cmd == "CMDS")
	{
		this->send_reply(client, RPL_HELPSTART, cmd, "** Available IRC Commands **");
		it = parameters.begin();
		while (it != parameters.end())
		{
			if (it->second.empty())
				this->send_reply(client, RPL_HELPTXT, cmd, it->first);
			else
				this->send_reply(client, RPL_HELPTXT, cmd, it->first + " " + it->second);
			it++;
		}
		this->send_reply(client, RPL_ENDOFHELP, cmd, "End of command list.");
		return (0);
	}
	if (descripts.find(cmd) == descripts.end())
	{
		this->send_error(client, ERR_HELPNOTFOUND, cmd);
		return (0);
	}
	this->send_reply(client, RPL_HELPSTART, cmd, "** " + cmd + " command **");
	this->send_reply(client, RPL_HELPTXT, cmd, descripts[cmd]);
	if (parameters[cmd].empty())
		this->send_reply(client, RPL_HELPTXT, cmd, "Syntax: " + cmd);
	else
		this->send_reply(client, RPL_HELPTXT, cmd, "Syntax: " + cmd + " " + parameters[cmd]);
	this->send_reply(client, RPL_ENDOFHELP, cmd, "End of help.");
	return (0);
}
