# Ricoh SP 201 CUPS Driver for macOS

A CUPS filter driver for Ricoh Aficio SP 201/201N and similar GDI printers on macOS.

These printers use a proprietary GDI protocol with JBIG-compressed raster data wrapped in PJL commands. This driver converts CUPS raster input to the printer's native format.

## Supported Printers

- Ricoh Aficio SP 201
- Ricoh Aficio SP 201N
- May work with other Ricoh SP 200 series printers (untested)

## Requirements

- macOS with CUPS
- MacPorts with jbigkit installed:
  ```bash
  sudo port install jbigkit
  ```

## Building

```bash
cc -o rastertoricohjbig rastertoricohjbig.c \
    -I/opt/local/include \
    -L/opt/local/lib \
    -ljbig \
    -lcups

# Fix library path for installation
install_name_tool -change /opt/local/lib/libjbig.2.dylib \
    @executable_path/libjbig.2.dylib rastertoricohjbig
```

## Installation

```bash
# Copy the filter
sudo cp rastertoricohjbig /usr/libexec/cups/filter/
sudo chmod 755 /usr/libexec/cups/filter/rastertoricohjbig

# Copy the required library
sudo cp /opt/local/lib/libjbig.2.dylib /usr/libexec/cups/filter/
sudo chmod 755 /usr/libexec/cups/filter/libjbig.2.dylib

# Install the PPD
sudo cp rsp201.ppd /usr/share/cups/model/

# Add the printer (adjust the device URI for your setup)
sudo lpadmin -p RICOH_SP_201N -v usb://RICOH/SP%20201N -P /usr/share/cups/model/rsp201.ppd -E
```

Or update an existing printer:
```bash
sudo lpadmin -p RICOH_SP_201N -P rsp201.ppd
```

Restart CUPS after installation:
```bash
sudo launchctl stop org.cups.cupsd
sudo launchctl start org.cups.cupsd
```

## How It Works

1. CUPS converts the input document to raster format using `cgpdftoraster`
2. This filter receives the CUPS raster data
3. Each page is encoded to JBIG format using libjbig
4. The JBIG data is wrapped in PJL commands and sent to the printer

## License

MIT License

Copyright (c) 2024

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## Acknowledgments

- Based on protocol analysis from the [ricoh-sp100](https://github.com/madlynx/ricoh-sp100) project
- Uses [jbigkit](https://www.cl.cam.ac.uk/~mgk25/jbigkit/) for JBIG encoding
