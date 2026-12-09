.. _knx_iot_tools:

KNX IoT tools
#############

.. contents::
   :local:
   :depth: 2

Use the tools listed on this page to test :ref:`knx_iot_samples` and develop KNX IoT applications with the |addon|.
For an end-to-end workflow that uses several of these tools together, see the :ref:`knx_iot_quickstart`.

.. _knx_iot_tools_ets:

Engineering Tool Software (ETS)
*******************************

The `ETS tool`_ is the standard KNX engineering tool.
In a KNX IoT installation, it acts as the Management Client (MaC): it discovers devices, runs the SPAKE2+ PASE handshake, installs credentials and access tokens, assigns Individual Addresses, and downloads group and parameter tables.

The :ref:`knx_iot_samples` use MaC commissioning by default.
ETS is the usual MaC in production engineering workflows.
Use ETS **6.4 or later** with compatible product entries for your application.

ETS identifies devices by serial number (:option:`CONFIG_KNX_SERIAL_NUMBER`), so each device in the same project needs a unique serial number.
For commissioning steps, including the device onboarding QR code, see :ref:`knx_iot_quickstart` and :ref:`knx_iot_addon_commissioning`.
To commission the samples without ETS, use the :ref:`knx_iot_tools_configuration_client`.
ETS can also update the software of KNX IoT devices with KNX firmware packages (see `ETS native firmware updates`_).

.. _knx_iot_tools_eitt:

KNX Interworking Test Tool (EITT)
*********************************

The |EITT| is the official KNX test and analysis software used to verify KNX IoT compliance.
KNX manufacturers mainly use it during development, and KNX accredited test labs (ATLs) use it during certification and validation.
You must be a KNX member or an ATL to license and download EITT through your `MyKNX`_ account.

Use EITT with the :ref:`knx_iot_certification_sample` sample and the KNX IoT certification test template.

EITT reaches the device over IPv6 in the same way ETS does during commissioning.
You need a :ref:`knx_iot_tools_thread_border_router` on the same local network as the EITT host when the device runs KNX IoT over Thread.

.. _knx_iot_tools_configuration_client:

KNX IoT Point API Configuration Client
**************************************

The `KNX IoT Point API Configuration Client`_ is a Python command-line tool from the KNX Association for communicating with KNX IoT Point API devices on the network.
It bundles the commissioning and runtime protocols (including SPAKE2+ PASE, OSCORE, CoAP, and S-Mode group messaging) so you can script device bring-up and tests without running :ref:`knx_iot_tools_ets`.

Typical uses include discovering devices on the local network, assigning an Individual Address, exercising group communication, reading or writing Point API resources, or pushing firmware images.
This makes it useful for automated integration checks, lab setups, and early validation of firmware built with the |addon|.

The source code, setup steps, and example command sequences are in the `KNX IoT Point API Configuration Client`_ repository.
For a walkthrough of the commissioning flow with the KNX IoT Point API demo devices, see the `KNX IoT Python client example`_.
For the commissioning and software update steps for the light switch samples, see :ref:`knx_iot_quickstart`.

KNX IoT over Thread tools
*************************

You can use the following `Thread tools`_ when working with the |addon| using a KNX IoT over Thread setup.
ETS, EITT, and other IPv6 clients on your local network reach the Thread network through a Thread Border Router.

.. _knx_iot_tools_thread_border_router:

Thread Border Router
====================

The `Thread Border Router`_ provides connectivity from the IEEE 802.15.4 mesh to adjacent networks on other physical layers, such as Wi-Fi or Ethernet.

The :ref:`knx_iot_quickstart` uses an OpenThread Border Router (OTBR) so that the commissioning tool on the LAN (ETS or the Configuration Client) can reach the devices during commissioning.
See `Thread tools`_ for Border Router setup options.

nRF Sniffer for 802.15.4
========================

The `nRF Sniffer for 802.15.4`_ is a tool for learning about and debugging applications that use IEEE 802.15.4-based protocols, such as Thread.

nRF Thread Topology Monitor
===========================

`nRF Thread Topology Monitor`_ is a desktop application that connects to a Thread network over a serial link to visualize the topology of Thread devices.
