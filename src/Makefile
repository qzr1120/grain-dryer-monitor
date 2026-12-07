TARGETDB=db
TARGETFB=FB
TARGETUSART=usart
TARGETTCP=tcp

#编译器
CC = gcc
AR = ar

# 新增：项目头文件和 MySQL 头文件路径
CPPFLAGS = -I../inc $(shell mysql_config --cflags)

# 新增：编译警告和调试信息
CFLAGS = -Wall -Wextra -g

# 新增：MySQL 客户端库的链接参数
MYSQL_LIBS = $(shell mysql_config --libs)

#源码文件
SRCS= db_mysql.c  fb_display.c  rs485_recv.c  tcp_send.c

OBJS= $(SRCS:.c=.o)

all:$(OBJS)
	$(AR) -rc -o lib$(TARGETDB).a db_mysql.o
	$(CC) -shared -o lib$(TARGETDB).so db_mysql.o $(MYSQL_LIBS)

	$(AR) -rc -o lib$(TARGETFB).a fb_display.o
	$(CC) -shared -o lib$(TARGETFB).so fb_display.o

	$(AR) -rc -o lib$(TARGETUSART).a rs485_recv.o
	$(CC) -shared -o lib$(TARGETUSART).so rs485_recv.o

	$(AR) -rc -o lib$(TARGETTCP).a tcp_send.o
	$(CC) -shared -o lib$(TARGETTCP).so tcp_send.o



# 新增：头文件修改后，对应模块需要重新编译
db_mysql.o: db_mysql.c ../inc/db_mysql.h ../inc/datahead.h
fb_display.o: fb_display.c ../inc/fb_display.h ../inc/datahead.h
rs485_recv.o: rs485_recv.c ../inc/rs485_recv.h ../inc/datahead.h
tcp_send.o: tcp_send.c ../inc/tcp_send.h ../inc/datahead.h



%.o:%.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -c $< -o $@

clean:
	rm *.o *.a *.so


