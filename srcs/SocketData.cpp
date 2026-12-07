/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   SocketData.cpp                                     :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rmedeiro <rmedeiro@student.42lisboa.com    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/05 17:17:06 by rmedeiro          #+#    #+#             */
/*   Updated: 2026/12/07 13:53:09 by rmedeiro         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../bonus/includes/Bot.hpp"
#include "../includes/Server.hpp"
#include "../includes/Utils.hpp"
#include <cstring>

// EPOLLIN calls read handler to receive incoming data, while EPOLLOUT calls write handler 
// to send pending data.
int Server::handle_socket_data(int fd, int event, e_socket_type type)
{
	std::string *recv_buffer;
	std::string *send_buffer;
	t_request	*req;
	Bot			*bot;

	if (type == CLIENT_SOCKET)
	{
		if (this->_clients.find(fd) == this->_clients.end())
			return (SOCKET_ERROR);
		recv_buffer = &this->_clients[fd].get_recv_buffer();
		send_buffer = &this->_clients[fd].get_send_buffer();
	}
	else if (type == BOT_SOCKET)
	{
		bot = this->findBot_byRequest(fd);
		if (!bot)
			return (SOCKET_ERROR);
		req = bot->get_request(fd);
		if (!req)
			return (SOCKET_ERROR);
		recv_buffer = &req->recv_buffer;
		send_buffer = &req->send_buffer;
	}
	else
		return (SOCKET_ERROR);
	if (event == EPOLLIN) // EPOLLIN->socket is ready to receive data.
		return (this->handle_socket_read(fd, type, *recv_buffer));
	if (event == EPOLLOUT) // EPOLLOUT->socket is ready to send data.
		return (this->handle_socket_write(fd, type, *send_buffer));
	return (SOCKET_ERROR);
}

// recv() reads from non-blocking socket ->return nbr of bytes received, that are appended to 
// persistent receive buffer because tcp is a byte stream and dont preserve msg boundaries.
// recv() receive data FROM client through client socket
// incomplete msgs remain in client_buffer till more data is received with recv()
int Server::handle_socket_read(int fd, e_socket_type type, std::string &buffer)
{
	ssize_t		bytes;
	size_t		pos;
	char		data[4096];
	Bot			*bot;
	t_request	*req;

	std::vector<std::string> params;
	std::string msg;
	std::string cmd;
	bytes = recv(fd, data, sizeof(data), 0);
	if (bytes < 0)
		return (SOCKET_PENDING);
	if (bytes == 0) // peer closed connection
	{
		if (type == CLIENT_SOCKET)
			return (SOCKET_ERROR);
		else if (type == BOT_SOCKET)
		{
			bot = this->findBot_byRequest(fd);
			if (bot)
			{
				req = bot->get_request(fd);
				if (req)
					req->response_complete = true; // mark response as complete when remote peer closes connection
			}
		}
		return (SOCKET_SUCCESS);
	}
	buffer.append(data, bytes);
	if (type == BOT_SOCKET)
		return (SOCKET_SUCCESS);
	log_tcp(TCP_RECEIVE, fd, bytes, std::string(data, bytes));
	Client &client = this->_clients.find(fd)->second;
	if (client.get_quit())
		return (SOCKET_SUCCESS);
	pos = buffer.find("\r\n"); // msgs end \r\n ->separates complete msg from next one
	while (pos != std::string::npos)
	{
		if (pos > 510)
			return (SOCKET_ERROR);
		msg = buffer.substr(0, pos);
		buffer.erase(0, pos + 2);
		if (!msg.empty())
		{
			cmd.clear();
			params.clear();
			parse_msg(msg, cmd, params);
			if (!cmd.empty())
				this->execute_cmd(client, cmd, params);
			if (this->_restart || client.get_quit())
				return (SOCKET_SUCCESS);
		}
		pos = buffer.find("\r\n");
	}
	if (buffer.size() > 511)
		return (SOCKET_ERROR);
	if (buffer.size() == 511 && buffer[510] != '\r')
		return (SOCKET_ERROR);
	return (SOCKET_SUCCESS);
}

// send() writes pending data from send buffer-> return nbr of bytes accepted by send().
// since tcp writes may be partial only successfully sent bytes are removed, preserving 
// remaining data for next EPOLLOUT event. once buffer is empty, epoll_ctl() monitor
// to EPOLLIN only, preventing unnecessary EPOLLOUT events.
int Server::handle_socket_write(int fd, e_socket_type type, std::string &buffer)
{
	std::map<int, Client>::iterator it;
	epoll_event						ev;
	ssize_t							bytes;

	std::memset(&ev, 0, sizeof(ev));
	if (!buffer.empty())
	{
		bytes = send(fd, buffer.c_str(), buffer.size(), MSG_NOSIGNAL);
		if (bytes < 0)
			return (SOCKET_PENDING); // keep pending data for next event
		if (bytes == 0)
			return (SOCKET_ERROR);
		if (type == CLIENT_SOCKET)
			log_tcp(TCP_SEND, fd, bytes, buffer.substr(0, bytes));
		buffer.erase(0, bytes); // rmv only bytes successfully sent
	}
	if (!buffer.empty())
		return (SOCKET_PENDING); // wait another EPOLLOUT if there is still data to send
	if (type == CLIENT_SOCKET)
	{
		it = this->_clients.find(fd);
		if (it == this->_clients.end())
			return (SOCKET_ERROR);
		if (it->second.get_quit())
		{
			this->close_connections(CLIENT_DISCONNECT, fd);
			return (SOCKET_SUCCESS);
		}
	}
	ev.events = EPOLLIN;
	ev.data.fd = fd;
	if (epoll_ctl(this->_epoll_fd, EPOLL_CTL_MOD, fd, &ev) < 0) // all data was sent->monitor only incoming data
		return (SOCKET_ERROR);
	return (SOCKET_SUCCESS);
}
