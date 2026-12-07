/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Bot.cpp                                            :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rmedeiro <rmedeiro@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/16 13:13:28 by rmedeiro          #+#    #+#             */
/*   Updated: 2026/12/07 14:08:35 by rmedeiro         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/Server.hpp"
#include "../../includes/Utils.hpp"
#include "../includes/Bot.hpp"
#include "../includes/BotUtils.hpp"

// init bot and loads personality and master config files to build system prompt 
// that defines bot's behavior
Bot::Bot(std::string name, std::string persona_path) : _epoll_fd(-1), _name(name)
{
	std::ostringstream buffer;
	size_t 			   i;
	
	std::ifstream master_file(BOT_MASTER_FILE);
	if (!master_file.is_open())
	throw std::runtime_error("Could not open master file: " + std::string(BOT_MASTER_FILE));
	std::ifstream persona_file(persona_path.c_str());
	if (!persona_file.is_open())
		throw std::runtime_error("Could not open personality file: " + persona_path);
	buffer << persona_file.rdbuf() << "\n" << master_file.rdbuf();
	this->_personality = buffer.str();
	i = 0;
	while (i < this->_personality.size() && std::isspace(static_cast<unsigned char>(this->_personality[i])))
		i++;
	if (i == this->_personality.size())
		throw std::runtime_error("Personality content is empty");
	this->log_debug("", "");
}

Bot::~Bot()
{
	this->cleanup(BOT_SHUTDOWN, -1, NULL); // clear all bot requests and memory
}

std::string Bot::getName(void) const
{
	return (this->_name);
}

void Bot::set_epoll_fd(int epoll_fd)
{
	this->_epoll_fd = epoll_fd;
}

bool Bot::has_request(int bot_fd) const
{
	return (this->_requests.find(bot_fd) != this->_requests.end()); // check if bot_fd exists in requests map
}

void Bot::clear_channel(const std::string &channel)
{
	this->_chan_memory.erase(irc_lower(channel));
}

// clears user memory on client disconnection or all conversation memory when 
// bot is removed or server shuts down, removes matching request sockets from epoll,
// closes their fds and erases their entries from request map.
void Bot::cleanup(clear_type type, int fd, Server *server)
{
	std::map<int, t_request>::iterator requestit;
	std::map<int, Client>::iterator    client_it;
	std::string 					   msg;
	int 							   bot_fd;
	int 							   client_fd;

	if (type == CLIENT_DISCONNECTED)
		this->_user_memory.erase(fd);
	else if (type == BOT_SHUTDOWN || type == BOT_REMOVED)
	{
		this->_user_memory.clear();
		this->_chan_memory.clear();
	}
	requestit = this->_requests.begin();
	while (requestit != this->_requests.end())
	{
		bot_fd = requestit->first;
		client_fd = requestit->second.client_fd;
		if (type != BOT_SHUTDOWN && type != BOT_REMOVED && !(type == CLIENT_DISCONNECTED && client_fd == fd)
			&& !((type == REQUEST_COMPLETED || type == REQUEST_FAILED) && bot_fd == fd))
		{
			requestit++;
			continue ;
		}
		if (this->_epoll_fd != -1)
			epoll_ctl(this->_epoll_fd, EPOLL_CTL_DEL, bot_fd, NULL);
		close(bot_fd);
		this->_requests.erase(requestit++);
		if ((type == REQUEST_FAILED || type == BOT_REMOVED) && server != NULL)
		{
			client_it = server->getClients().find(client_fd);
			if (client_it != server->getClients().end() && client_it->second.get_registered() && !client_it->second.get_quit())
			{
				if (type == BOT_REMOVED)
					msg = this->getName() + " has been removed";
				else
					msg = this->getName() + " is unavailable.";
				server->send_notice(client_it->second, msg);
			}
		}
	}
}

t_request *Bot::get_request(int fd)
{
	std::map<int, t_request>::iterator it;
	it = this->_requests.find(fd);
	if (it == this->_requests.end())
		return (NULL);
	return (&it->second);
}

// builds an http post request to ollama /api/chat endpoint using JSON.
// includes Qwen model, bot personality, client identity, operator status, history 
// and current user question, disables streaming to receive a single JSON response 
// and configures generation params such as context size, temperature and token limit.
std::string Bot::create_request(Client &client, const std::string &channel, const std::string &question)
{
	std::string content;
	std::string request;
	std::string memory;

	if (channel.empty())
		memory = this->_user_memory[client.get_client_fd()];
	else
		memory = this->_chan_memory[irc_lower(channel)];
	content = "{\"model\":\"qwen:latest\",";
	content += "\"messages\":[";
	content += "{\"role\":\"system\",\"content\":\"";
	content += convert_json(this->_personality, JSON_ESCAPE);
	content += " The user's current name is " + convert_json(client.get_nick(), JSON_ESCAPE) + ".";
	if (client.is_server_op())
		content += " The current user is a Server Operator";
	else
		content += " The current user is not a Server Operator";
	content += ".\"}";
	if (!memory.empty())
		content += "," + memory;
	content += ",{\"role\":\"user\",\"content\":\"";
	content += convert_json(client.get_nick() + ": " + question, JSON_ESCAPE) + "\"}],";
	content += "\"stream\":false," // returns a single json response instead of streaming partial responses
    "\"keep_alive\":\"10m\","
    "\"options\":{\"num_predict\":512," // max nbr of generated tokens
    "\"num_ctx\":4096,"
    "\"temperature\":0.7,"
    "\"repeat_penalty\":1.2}}";
	request = "POST /api/chat HTTP/1.1\r\n";
	request += "Host: 127.0.0.1:11434\r\n";
	request += "Content-Type: application/json\r\n";
	request += "Content-Length: " + nb_to_str(content.size()) + "\r\n";
	request += "Connection: close\r\n\r\n";
	request += content;
	this->log_debug("Request for " + client.get_nick(), question);
	return (request);
}

// creates a separate non-blocking tcp socket to connect to local Ollama http api at 127.0.0.1:11434.
// registers bot socket in server's shared epoll instance with EPOLLOUT to monitor connection 
// completion and readiness for sending.
// stores request in a map indexed by its bot socket fd, allowing multiple independent requests to be 
// handled w/out blocking server.
bool Bot::start_request(Client &client, const std::string &channel, const std::string &question)
{
	sockaddr_in	addr;
	epoll_event	event;
	t_request	req;
	int			bot_fd;
	int			res;

	if (this->_epoll_fd < 0)
		return (false);
	if (!client.get_registered() || client.get_quit())
		return (false);
	req.client_fd = client.get_client_fd();
	req.nick = client.get_nick();
	req.channel = irc_lower(channel);
	req.response_complete = false;
	req.question = question;
	req.send_buffer = this->create_request(client, channel, question);
	req.recv_buffer = "";
	bot_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (bot_fd < 0)
		return (false);
	if (fcntl(bot_fd, F_SETFL, O_NONBLOCK) < 0)
	{
		close(bot_fd);
		return (false);
	}
	std::memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_port = htons(11434);
	addr.sin_addr.s_addr = inet_addr("127.0.0.1");
	res = connect(bot_fd, (sockaddr *)&addr, sizeof(addr));
	if (res < 0 && errno != EINPROGRESS)
	{
		close(bot_fd);
		return (false);
	}
	event.events = EPOLLOUT;
	event.data.fd = bot_fd;
	if (epoll_ctl(this->_epoll_fd, EPOLL_CTL_ADD, bot_fd, &event) < 0)
	{
		close(bot_fd);
		return (false);
	}
	try
	{
		this->_requests.insert(std::make_pair(bot_fd, req));
	}
	catch (const std::exception &)
	{
		epoll_ctl(this->_epoll_fd, EPOLL_CTL_DEL, bot_fd, NULL);
		close(bot_fd);
		throw;
	}
	return (true);
}

// validate http response and extracts assistant content from JSON response, handling escaped 
// chars and quotes, processes response line by line, sanitizing invalid chars.
// appends msgs to client's send buffer and enables EPOLLOUT so they are sent by main event loop.
// stores question and answer in memory to provide conversational context for future requests
void Bot::process_bot_response(t_request &req, Server &server)
{
	std::map<int, Client>::iterator client_it;
	std::vector<std::string> 		params;
	std::istringstream 				iss;
	std::string 				   *memory;
	std::string 					answer;
	std::string 					line;
	std::string 					cmd;
	epoll_event 					event;
	size_t 							start;
	size_t 							end;
	size_t 							i;

	if (req.recv_buffer.find("HTTP/1.1 200 ") != 0)
	{
		this->log_debug("HTTP Error", req.recv_buffer);
		throw std::runtime_error("Ollama HTTP error.");
	}
	start = req.recv_buffer.find("\"content\":\"");
	if (start == std::string::npos)
		throw std::runtime_error("No response from Ollama.");
	start += 11;
	end = start;
	while (end < req.recv_buffer.size())
	{
		if (req.recv_buffer[end] == '\\' && end + 1 < req.recv_buffer.size())
			end += 2;
		else if (req.recv_buffer[end] == '"')
			break ;
		else
			end++;
	}
	if (end == req.recv_buffer.size())
		throw std::runtime_error("Incomplete Ollama response.");
	answer = convert_json(req.recv_buffer.substr(start, end - start), JSON_UNESCAPE);
	this->log_debug("Response to " + req.nick, answer);
	client_it = server.getClients().find(req.client_fd);
	if (client_it == server.getClients().end())
		return ;
	Client &client = client_it->second;
	if (!client.get_registered() || client.get_quit())
		return ;
	iss.str(answer);
	while (std::getline(iss, line))
	{
		if (client.get_quit())
			return ;
		if (!line.empty() && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);
		if (line.empty())
			continue ;
		i = 0;
		while (i < line.size())
		{
			if (line[i] == '\r' || line[i] == '\0')
				line[i] = ' ';
			i++;
		}
		cmd.clear();
		params.clear();
		parse_msg(line, cmd, params);
		if (!cmd.empty() && is_irc_cmd(cmd))
			server.execute_cmd(client, cmd, params);
		else
			client.get_send_buffer() += ":" + this->_name + "!IRCserv@127.0.0.1 PRIVMSG " + client.get_nick() + " :" + line + "\r\n";
	}
	if (client.get_quit())
		return ;
	if (!client.get_send_buffer().empty())
	{
		event.events = EPOLLIN | EPOLLOUT;
		event.data.fd = client.get_client_fd();
		if (epoll_ctl(server.get_epoll_fd(), EPOLL_CTL_MOD, event.data.fd, &event) < 0)
			throw std::runtime_error("IRC: epoll_ctl() failed.");
	}
	if (req.channel.empty())
		memory = &this->_user_memory[req.client_fd];
	else
		memory = &this->_chan_memory[irc_lower(req.channel)];
	if (!memory->empty())
		*memory += ",";
	*memory += "{\"role\":\"user\",\"content\":\"" + convert_json(req.nick + ": " + req.question, JSON_ESCAPE) + "\"}";
	*memory += ",{\"role\":\"assistant\",\"content\":\"" + convert_json(answer, JSON_ESCAPE) + "\"}";
}

// handles Ollama socket events from server's epoll loop, uses bot fd to identify corresponding 
// active HTTP request.
// EPOLLOUT sends pending HTTP request data through shared socket handler.
// EPOLLIN receives and accumulates HTTP response data in receive buffer.
// waits until response is marked as complete before processing it.
// once completed, removes socket from epoll, closes its fd and releases request resources. 
bool Bot::handle_bot_event(Server &server, int bot_fd, int events)
{
	std::map<int, t_request>::iterator it;
	int 							   status;

	try
	{
		it = this->_requests.find(bot_fd);
		if (it == this->_requests.end())
			return (false);
		if (events & EPOLLERR)
			throw std::runtime_error("Ollama socket error.");
		if (events & EPOLLOUT)
		{
			status = server.handle_socket_data(bot_fd, EPOLLOUT, BOT_SOCKET);
			if (status == SOCKET_ERROR)
				throw std::runtime_error("Ollama send error.");
		}
		if (events & EPOLLIN)
		{
			status = server.handle_socket_data(bot_fd, EPOLLIN, BOT_SOCKET);
			if (status == SOCKET_ERROR)
				throw std::runtime_error("Ollama recv error.");
		}
		if ((events & EPOLLHUP) && !(events & EPOLLIN) && !it->second.response_complete)
			throw std::runtime_error("Ollama connection closed unexpectedly.");
		if (!it->second.response_complete)
			return (true);
		this->process_bot_response(it->second, server);
		this->cleanup(REQUEST_COMPLETED, bot_fd, &server);
		return (true);
	}
	catch (const std::exception &e)
	{
		std::cerr << this->_name << ": " << e.what() << std::endl;
		try
		{
			this->cleanup(REQUEST_FAILED, bot_fd, &server);
		}
		catch (const std::exception &error)
		{
			std::cerr << this->_name << " cleanup: " << error.what() << std::endl;
		}
		return (false);
	}
}
