CXX      = g++
CXXFLAGS = -Wall -Wextra -Werror -std=c++17 \
           -I./include -I../server/include -I../libs/myteams
LDFLAGS  = -luuid -L../libs/myteams -lmyteams

NAME     = ../myteams_cli

SRC  = src/main.cpp               \
       src/CliState.cpp           \
       src/CliLoop.cpp            \
       src/CliRecv.cpp            \
       src/CliInput.cpp           \
       ../server/src/Protocol.cpp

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
