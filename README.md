# Nimbus

A lightweight command-line tool for controlling display brightness, contrast, and other VCP (Video Control Protocol) settings across both laptop backlights and external monitors via DDC/CI.

Nimbus provides a unified interface for display control, automatically detecting and supporting both internal laptop displays (via `/sys/class/backlight`) and external monitors (via DDC/CI through ddcutil).

## Features

- **Unified Display Control**: Seamlessly handles both laptop backlights and external monitors
- **VCP Support**: Direct control of any VCP feature code in hexadecimal format
- **Label-based Commands**: Human-friendly labels for common settings (light, brightness, contrast, etc.)
- **Percentage Support**: Set values as percentages (e.g., `light=50%`)
- **Multi-display Support**: Automatically detects and lists all available displays
- **Capability Detection**: Reports which features each display supports
- **Minimal Dependencies**: Only requires `ddcutil` for external monitor support

### Supported Labels

- `light` / `brightness` - Backlight or brightness (prefers backlight when available)
- `backlight` - Backlight control only
- `contrast` - Display contrast
- `gamma` - Gamma correction
- `temperature` - Color temperature

## Usage

### List Available Displays

```bash
nimbus list
```

### Set Display Values

```bash
# Set brightness to 50%
nimbus set light=50%

# Set contrast to 75
nimbus set contrast=75

# Set multiple values at once
nimbus set light=80%, contrast=60

# Direct VCP control (hexadecimal)
nimbus set 10=80  # Set brightness VCP to 80
```

### Get Display Values

```bash
# Get current brightness
nimbus get light

# Get brightness range (min/current/max)
nimbus get min/light/max

# Get multiple values
nimbus get light, contrast

# Direct VCP query
nimbus get 10  # Get brightness VCP value
```

### Advanced Usage

```bash
# Get minimum value only
nimbus get light_min

# Get maximum value only  
nimbus get light_max

# Get current and maximum
nimbus get light/max
```

## Installation

### Dependencies

- `ddcutil` - For external monitor DDC/CI support
- `gcc` - For compilation

### Build

```bash
make
```

### Install

```bash
sudo make install  # If you add an install target
```

## How It Works

Nimbus operates in two modes:

1. **Backlight Mode**: For laptop displays, reads from and writes to `/sys/class/backlight/*/brightness`
2. **DDC/CI Mode**: For external monitors, uses ddcutil to communicate via the Display Data Channel

The tool automatically detects display capabilities and routes commands to the appropriate backend. When using the `light` label, it prefers backlight control over DDC brightness when both are available.

## Performance

- Display enumeration is cached during command execution
- VCP commands are sent directly to the first available display
- Label-based commands automatically find the best display for each feature
- No persistent daemon or background processes

## Troubleshooting

- **No displays found**: Ensure you have `ddcutil` installed and proper permissions for `/dev/i2c-*` devices
- **Permission denied**: You may need to add your user to the `i2c` group or run with `sudo` for DDC/CI access
- **VCP not supported**: Not all displays support all VCP codes; use `nimbus list` to see capabilities
- **Backlight not found**: Laptop displays may not expose backlight controls via `/sys/class/backlight`

## Roadmap

- [ ] Display selection by ID for multi-monitor setups
- [ ] Profile saving and loading
- [ ] Automatic brightness adjustment based on ambient light
- [ ] Integration with desktop environments
- [ ] Additional VCP feature support (color space, input selection, etc.)

## License

Nimbus is licensed under [AGPL-3.0](LICENSE.txt).
