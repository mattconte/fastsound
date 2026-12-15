# fastsound: an emulator's sound, unthrottled, sped up with its pitch kept.
# make builds the library into build/ and the test program, fastsound_test,
# here.
#
#   build/libfastsound.a  the library (plain C99 and libm)
#   fastsound_test        the checks, headless (./fastsound_test, or make test)
#
#   make                  build the library and fastsound_test
#   make libfastsound     just build/libfastsound.a
#   make test             build and run fastsound_test
#   make clean

CC		?= cc
AR		?= ar
B		:= build

CFLAGS		?= -g -O2
CFLAGS		+= -std=c99 -Wall -Wextra
CPPFLAGS	+= -MMD -MP -Isrc
LDLIBS		+= -lm

LIBFASTSOUND	:= $(B)/libfastsound.a

all: $(LIBFASTSOUND) fastsound_test

libfastsound: $(LIBFASTSOUND)

test: fastsound_test
	./fastsound_test

$(LIBFASTSOUND): $(B)/fastsound.o
	@mkdir -p $(@D)
	rm -f $@
	$(AR) rcs $@ $^

$(B)/%.o: src/%.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(B)/fastsound_test.o: test/fastsound_test.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

fastsound_test: $(B)/fastsound_test.o $(LIBFASTSOUND)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

clean:
	rm -rf $(B) fastsound_test

-include $(wildcard $(B)/*.d)

.PHONY: all libfastsound test clean
