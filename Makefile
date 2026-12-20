all: profiler.so test_app

profiler.so: profiler.c
	gcc -shared -fPIC profiler.c -o profiler.so -ldl -lpthread

test_app: test_app.c
	gcc -g test_app.c -o test_app

run: all
	LD_PRELOAD=./profiler.so ./test_app

gui: run
	python3 dashboard.py

clean:
	rm -f profiler.so test_app custom_target report.json