OBJS := main.o tpool.o

main: $(OBJS)
	$(CC) -o main $(OBJS)

main.o: main.c tpool.c tpool.h
	$(CC) -c main.c

tpool.o: tpool.c tpool.h
	$(CC) -c tpool.c

clean:
	-rm *.o main
