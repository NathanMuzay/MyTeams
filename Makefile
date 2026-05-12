all:
	$(MAKE) -C server
	$(MAKE) -C client

clean:
	$(MAKE) -C server clean
	$(MAKE) -C client clean

fclean:
	$(MAKE) -C server fclean
	$(MAKE) -C client fclean
	rm -f myteams_server myteams_cli

re: fclean all

.PHONY: all clean fclean re
