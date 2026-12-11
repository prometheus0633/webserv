NAME     =  webserv

CC       = c++

CFLAGS   = -Wall -Wextra -Werror -std=c++98

SRC      =  main.cpp \
			configParser/config.cpp \
			configParser/configParser.cpp \
			helpers/fileMgmnt.cpp \
			helpers/stringTools.cpp \
			run_server/run_server.cpp  run_server/setup_sockets.cpp\
			Client/Client.cpp\
			cgi/cgi.cpp cgi/handle_cgi.cpp\
			Client/response.cpp Client/routing_files.cpp\
			Client/upload_.cpp\


OBJDIR   = obj

OBJS     = $(SRC:%.cpp=$(OBJDIR)/%.o)

all: $(NAME)

$(NAME):  $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $@ 

$(OBJDIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJDIR) 

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re