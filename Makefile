CC := gcc
CFLAGS := -Wall -Wextra -O2
LDFLAGS := -lddcutil -ldrm

# Source files
SRC := source/main.c source/display.c source/ddc.c source/backlight.c

OBJ := $(SRC:.c=.o)

TARGET := nimbus

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ) $(LDFLAGS)

drm_test: $(DRM_OBJ)
	$(CC) $(DRM_CFLAGS) -o $@ $(DRM_OBJ) $(DRM_LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(DRM_OBJ) $(TARGET) $(DRM_TARGET)

.PHONY: all clean
