# **************************************************************************** #
#                                                                              #
#                                                         :::      ::::::::    #
#    Makefile                                           :+:      :+:    :+:    #
#                                                     +:+ +:+         +:+      #
#    By: rmedeiro <rmedeiro@student.42lisboa.com    +#+  +:+       +#+         #
#                                                 +#+#+#+#+#+   +#+            #
#    Created: 2026/09/27 23:34:05 by rmedeiro          #+#    #+#              #
#    Updated: 2026/12/03 22:03:33 by rmedeiro         ###   ########.fr        #
#                                                                              #
# **************************************************************************** #

NAME = ircserv

CXX = c++

CXXFLAGS = -Wall -Wextra -Werror -MMD -MP
CXXAFLAGS = -std=c++98

DEBUG_FLAGS = -g

OBJ_DIR = .objs
DBG_DIR = .objs-debug

SRCS = srcs/main.cpp \
       srcs/Server.cpp \
       srcs/Client.cpp \
	   srcs/SocketData.cpp \
       srcs/Channels.cpp \
	   srcs/Mode.cpp \
       srcs/Utils.cpp \
	   srcs/cmds/Registration.cpp \
	   srcs/cmds/Channel.cpp \
	   srcs/cmds/ServerOp.cpp \
	   srcs/cmds/Help.cpp \
	   srcs/cmds/Privmsg.cpp \
	   srcs/cmds/Whos.cpp \
	   srcs/cmds/Away.cpp \
	   srcs/cmds/BotCmd.cpp \
	   srcs/SendMessages.cpp \
       bonus/srcs/Bot.cpp \
	   bonus/srcs/BotUtils.cpp

OBJS = $(SRCS:%.cpp=$(OBJ_DIR)/%.o)
DBG_OBJS = $(SRCS:%.cpp=$(DBG_DIR)/%.o)

DEPS = $(OBJS:.o=.d)
DBG_DEPS = $(DBG_OBJS:.o=.d)

LOG_DIR = .logs

RESET = \033[0m
GREEN = \033[0;32m
RED = \033[0;31m
YELLOW = \033[0;33m
CYAN = \033[0;36m

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $(CXXAFLAGS) $(OBJS) -o $(NAME)
	mkdir -p $(LOG_DIR)
	@echo -e "$(GREEN)$(NAME) compiled!$(RESET)"

$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(CXXAFLAGS) -c $< -o $@

d: $(DBG_OBJS)
	$(CXX) $(CXXFLAGS) $(CXXAFLAGS) $(DEBUG_FLAGS) $(DBG_OBJS) -o $(NAME)
	@echo -e "$(CYAN)$(NAME) compiled with debug flags!$(RESET)"

$(DBG_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(CXXAFLAGS) $(DEBUG_FLAGS) -c $< -o $@

clean:
	rm -rf $(OBJ_DIR) $(DBG_DIR)
	rm -rf $(LOG_DIR)
	@echo -e "$(YELLOW)Object files removed!$(RESET)"

fclean: clean
	rm -f $(NAME)
	@echo -e "$(RED)Executables removed!$(RESET)"

re: fclean all
	@echo -e "$(GREEN)Recompiled $(NAME)!$(RESET)"

-include $(DEPS) $(DBG_DEPS)

.PHONY: all d clean fclean re
