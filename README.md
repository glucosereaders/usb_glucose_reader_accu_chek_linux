# usb_glucose_reader_accu_chek_linux
Read glucose measurements from Roche Accu-Chek Guide Me using USB connection on Linux





The Roche Accu-Chek Guide Me device implements the ISO/IEEE 11073 standard with device specialisation Glucose meter.  
The device implements the ISO/IEEE 11073-20601 application profile with the ISO/IEEE 11073-10417 device specialisation for glucose meters.

The code implemented is tested on a device with vendor id: 5946 and product id: 8662.  
The tested device reports supported protocol version 1 (IEEE std 11073-20601-2008).  
The device reports supported nomenclature version 1 (IEEE std 11073-10101-2004).  
The implementation is validated against the ISO/IEEE 11073-10417-2011 normative definition.  



To build:

Project uses C++20 modules:

- need libusb (libusb-1.0-0 and libusb-1.0-0-dev)
- need ninja (for c++ module scanning)
- need cmake (>= 3.22)

