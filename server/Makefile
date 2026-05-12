CXX      = g++
CXXFLAGS = -Wall -Wextra -Werror -std=c++17 \
           -I./include -I../libs/myteams
LDFLAGS  = -luuid -L../libs/myteams -lmyteams

NAME     = ../myteams_server

SRC  = src/main.cpp                  \
       src/Server.cpp                \
       src/Client.cpp                \
       src/Protocol.cpp              \
       src/DataStore.cpp             \
       src/Persistence.cpp           \
       src/commands/CmdDispatch.cpp  \
       src/commands/CmdAuth.cpp      \
       src/commands/CmdUsers.cpp     \
       src/commands/CmdTeams.cpp

OBJ  = $(SRC:.cpp=.o)

all: $(NAME)

$(NAME): $(OBJ)
	$(CXX) $(OBJ) -o $(NAME) $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re
