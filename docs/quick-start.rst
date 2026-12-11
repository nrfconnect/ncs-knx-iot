.. _knx_iot_quickstart:

Quick start guide
#################

.. contents::
   :local:
   :depth: 2

This guide demonstrates the basic KNX IoT workflow using the |addon| for the |NCS|.
It guides you through programming the light switch samples, joining them to a Thread network, commissioning them, testing the communication between them, and updating their software.
You can commission the samples with the `ETS tool`_ or, as an alternative to ETS, with the `KNX IoT Point API Configuration Client`_.

Overview
********

As part of this guide, you are going to program two KNX IoT samples onto two development kits, attach both devices to a Thread network, and use a commissioning tool to link them so that one device controls the other.

Each sample uses its default configuration, which enables the OpenThread Joiner and KNX commissioning by a Management and Commissioning Client (MaC), and has a clearly defined role:

* :ref:`knx_iot_light_switch_sensor_sample` implements the Light Switching Sensor Basic (LSSB) functional block and transmits switch on/off messages when you press its buttons.
* :ref:`knx_iot_light_switch_actuator_sample` implements the Light Switching Actuator Basic (LSAB) functional block and switches its loads, shown on LEDs, in response to messages from the sensor.

The commissioning tool acts as the MaC and reaches the devices through a Thread Border Router.
For an overview of the protocol flow, see :ref:`knx_iot_commissioning`.

Requirements
************

Before you start, make sure you have set up the |addon| as described in :ref:`knx_iot_setup`.

You also need:

* Two supported development kits, one for each sample.
* A Thread Border Router that makes the Thread network reachable from the host that runs the commissioning tool.
  This guide uses an OpenThread Border Router (OTBR), but another Border Router can be used.

You also need one of the following commissioning tools:

.. tabs::

   .. group-tab:: ETS

      * `ETS tool`_ version 6.4 or later, with compatible product entries for the light switch actuator and sensor.
        You can find these entries in the ETS :guilabel:`Catalog` under :guilabel:`KNX Association` -> :guilabel:`KNX Virtual` -> :guilabel:`IoT Demo Sensor/Actuator`, or download them from the `KNX IoT virtual LSxB product entry`_.

   .. group-tab:: Configuration client

      * The `KNX IoT Point API Configuration Client`_, with Python 3.12 or later and `Poetry`_.
        Clone the repository and install the client from its root directory:

        .. code-block:: console

           poetry install

        The host that runs the client must be able to discover the devices with mDNS, which the Border Router advertises on the adjacent network.

The product entry uses manufacturer code ``0x00FA``, which is assigned to the KNX Association.
The samples use this code for demonstration purposes.
The following serial numbers identify the devices:

.. list-table::
   :header-rows: 1
   :widths: auto

   * - Sample
     - Serial number
   * - Actuator
     - ``00fa10020900``
   * - Sensor
     - ``00fa10020700``

The serial number is set with the :option:`CONFIG_KNX_SERIAL_NUMBER` Kconfig option.
ETS and the configuration client identify devices by serial number, so if you commission more than one device of the same sample, set a unique serial number for each of them.
The example project files of the configuration client match the default serial numbers and the default SPAKE2+ password (:option:`CONFIG_KNX_IOT_PASSWORD`) of the samples.

You can also use the nRF54L15 TAG for the sensor.
The TAG has a single button and an RGB LED.
For its user interface, see the :ref:`knx_iot_light_switch_sensor_sample` page.

Program the samples
*******************

To program the samples, complete the following steps:

.. tabs::

   .. group-tab:: nRF Connect for VS Code

      1. Open the :file:`samples/light_switch_actuator` folder in VS Code with the nRF Connect extension installed.
      #. Create a build configuration for a supported board target, for example ``nrf54l15dk/nrf54l15/cpuapp``.
      #. Build the sample and flash it to the first development kit.
      #. Repeat the previous steps for the :file:`samples/light_switch_sensor` folder and flash the sensor sample to the second development kit.

   .. group-tab:: Command line

      From the |addon| directory, build and flash the default configuration of each sample:

      .. code-block:: console

         west build -b nrf54l15dk/nrf54l15/cpuapp -d build/actuator samples/light_switch_actuator
         west flash -d build/actuator --erase

         west build -b nrf54l15dk/nrf54l15/cpuapp -d build/sensor samples/light_switch_sensor
         west flash -d build/sensor --erase


Join the Thread network
***********************

The samples start the Joiner automatically with PSKd ``N0RD1C``.
The following steps use OTBR and its ``ot-ctl`` interface.
If you use another Border Router, follow its equivalent commissioning procedure and then verify the attachment.

Complete the following steps for each device:

#. Optionally, retrieve the device EUI-64 by running the following command in the device shell.
   If the shell is disabled (for example, in the release configuration), skip this step and authorize the Joiner using the wildcard method described later.

   .. code-block:: console

      ot eui64

#. On the OTBR host, start the Commissioner and authorize the Joiner:

   .. code-block:: console

      ot-ctl commissioner start
      ot-ctl commissioner joiner add <EUI64> N0RD1C

   It is also possible to authorize the Joiner without specifying its EUI-64.
   Just make sure only one device is trying to join the network in this scenario.

   .. code-block:: console

      ot-ctl commissioner joiner add "*" N0RD1C

#. Wait until **LED 0** remains on, indicating that the device has attached to the Thread network.
   If the device does not attach, press **Button 0** to retry the Joiner.

If the Commissioner authorization expires before the device joins, repeat the authorization and retry the Joiner.

.. note::

   The commissioning tool requires the samples to be attached to a Thread network that is reachable from its host.
   Thread commissioning is not required if you provision the Thread Operational Dataset manually.
   For the available Thread configuration overlays, see the Configuration section of the sample pages.

Commission the devices
**********************

After both devices have attached to the Thread network, complete the following steps:

.. tabs::

   .. group-tab:: ETS

      #. Create an ETS project and add an IoT line.
      #. Add the actuator and sensor product entries to the line.
      #. Read each device's onboarding QR string from its shell:

         .. code-block:: console

            knx_iot qr_code

      #. Enter the corresponding QR string in ETS when prompted for the device certificate.
      #. Link the switch and status group objects of the sensor and actuator.
      #. In the ETS topology view, right-click each device and select :guilabel:`Download` > :guilabel:`Download All`.
      #. Press **Button 1** to enable programming mode or select an option to program the device via the serial number.
         **LED 1** blinks while programming mode is active.
         You can also enable programming mode from the shell with ``knx_iot pm 1``.

   .. group-tab:: Configuration client

      Run the following commands from the root directory of the configuration client repository.
      The commands use the example project files in the :file:`data/projects/default-project` directory, which are prepared for the light switch samples.

      #. Discover the devices:

         .. code-block:: console

            poetry run knxiotclient discover

         Make sure that the output lists the sensor and the actuator by their serial numbers.

      #. Onboard each device and assign its Individual Address:

         For the sensor:

         .. code-block:: console

            poetry run knxiotclient configure-ia -sn 00fa10020700 \
              --security-file "data/projects/default-project/oscore_contexts/Project Security.csv" \
              --barcode-file data/projects/default-project/barcodes/DeviceBarcodes.txt

         For the actuator:

         .. code-block:: console

            poetry run knxiotclient configure-ia -sn 00fa10020900 \
              --security-file "data/projects/default-project/oscore_contexts/Project Security.csv" \
              --barcode-file data/projects/default-project/barcodes/DeviceBarcodes.txt

         The ``configure-ia`` command takes the SPAKE2+ password from the barcode file and runs the PASE handshake.
         It then installs the OSCORE tool key from the :file:`Project Security.csv` file and assigns the Individual Address ``3.2.11`` to the sensor and ``3.2.12`` to the actuator.
         The command addresses the device by its serial number, so programming mode is not needed.

      #. Download the application configuration to each device:

         For the sensor:

         .. code-block:: console

            poetry run knxiotclient configure-ap -sn 00fa10020700 \
              --security-file "data/projects/default-project/oscore_contexts/Project Security.csv" \
              --config-file data/projects/default-project/devices/configure_ap_3211_lssb.csv

         For the actuator:

         .. code-block:: console

            poetry run knxiotclient configure-ap -sn 00fa10020900 \
              --security-file "data/projects/default-project/oscore_contexts/Project Security.csv" \
              --config-file data/projects/default-project/devices/configure_ap_3212_lsab.csv

         The ``configure-ap`` command writes the group object, recipient, and publisher tables and installs the group OSCORE keys.
         The configuration links the first channel of both devices with group addresses ``2/3/4`` and ``2/3/5``, and the second channel with group addresses ``2/3/6`` and ``2/3/7``.

      If you change the serial number or the SPAKE2+ password of a sample, update the barcode file and the configuration files to match.
      For all commands and options, and for generating configuration files from an ETS project export, see the `KNX IoT Point API Configuration Client CLI reference`_.

After commissioning, **LED 1** remains on.

Test the network
****************

After commissioning both devices, test the interaction between them:

1. Press **Button 2** on the development kit programmed with the sensor sample to turn on the actuator's **LED 2**.
#. Press **Button 2** on the sensor again to turn off the actuator's **LED 2**.
#. If you linked the second channel, repeat the previous steps with **Button 3** on the sensor and **LED 3** on the actuator.

The actuator stores the light state and restores it after a reboot.

.. note::
   In installations with more devices, a restarted device can also read the current light state from the group.
   To enable this, set the Read on Init (I), Write (W), and Update (U) flags in ETS on the group object that should be updated at startup, for example the status group object of the sensor.
   The I flag sends the read request at startup, and the W and U flags let the response update the value.
   The read request is answered only by a device whose group object on the same group address has the Read (R) flag set, for example the status group object of an actuator.
   If no device answers, the actuator keeps its stored light state.

.. _knx_iot_swu_testing:

Update the device software
**************************

The samples are built with the MCUboot bootloader and support KNX IoT software update.
The following steps update the sensor to a new version over the Thread network.
You can update the actuator in the same way.
For how a software update works, see :ref:`knx_iot_swu`.

Build the update image
======================

To build the update image, complete the following steps:

#. In the :file:`samples/light_switch_sensor/VERSION` file, increase the version, for example by incrementing ``PATCHLEVEL``.
   The new version lets you check that the update was applied.
#. Build the sensor sample again, but do not flash it:

   .. code-block:: console

      west build -d build/sensor samples/light_switch_sensor

   In the |nRFVSC|, build the sensor build configuration again.
   The signed update image is :file:`build/sensor/light_switch_sensor/zephyr/zephyr.signed.bin`.

Update the device
=================

To transfer the update image to the sensor and apply it, complete the following steps:

.. tabs::

   .. group-tab:: ETS

      ETS accepts only KNX firmware packages with a signed manifest.
      For how to create and sign a package from the update image, see the `KNX firmware update documentation`_.
      For how to update the sensor with the signed package, see `ETS native firmware updates`_.

   .. group-tab:: Configuration client

      Replace ``<addon_path>`` with the path to the |addon| directory.

      #. From the |addon| directory, create a KNX firmware package from the update image with the :file:`scripts/make_knxfwp.py` script:

         .. code-block:: console

            python3 scripts/make_knxfwp.py build/sensor/light_switch_sensor/zephyr/zephyr.signed.bin \
              build/sensor.knxfwp <new_version>

         Replace ``<new_version>`` with the new version from the :file:`VERSION` file, in the ``VERSION_MAJOR.VERSION_MINOR.PATCHLEVEL.VERSION_TWEAK`` format.
         The script creates the :file:`Manifest.xml` file of the package and calculates the hash of the update image.
         Its default manufacturer ID (``250``) and hardware reference (``00FA000102030405``) match the light switch samples.
         For the package format and the values for the other samples, see :ref:`knx_iot_swu_package`.
         To list all options of the script, run it with ``--help``.

         .. caution::
            The :file:`scripts/make_knxfwp.py` script is intended for testing and development only.
            It creates an unsigned package with development default values.
            Do not use it to create software packages for production devices.
            ETS does not accept the unsigned package.

      #. From the root directory of the configuration client repository, transfer the package to the sensor:

         .. code-block:: console

            poetry run knxiotclient update-firmware -sn 00fa10020700 \
              --security-file "data/projects/default-project/oscore_contexts/Project Security.csv" \
              --firmware <addon_path>/build/sensor.knxfwp

         The client checks that the hardware reference of the package matches the sensor, and writes the update image to the sensor in blocks.
         When the transfer completes, the client prints the pending firmware version, which is the new version.

      #. From the same directory, apply the update:

         .. code-block:: console

            poetry run knxiotclient activate-firmware -sn 00fa10020700 \
              --security-file "data/projects/default-project/oscore_contexts/Project Security.csv"

         The sensor reboots, and MCUboot verifies and installs the new image.
         The client waits until the sensor is reachable again and prints the active firmware version.

      For all options of the software update commands, see the `KNX IoT Point API Configuration Client CLI reference`_.

After the update, the sensor logs ``Software update applied`` and reports the new firmware version.
The sensor keeps its Thread network and KNX configuration, so you do not need to commission it again.
To check that it still works, repeat the steps in `Test the network`_.

Next steps
**********

After you complete this quick start guide, we recommend that you get familiar with the following topics:

* If you want to learn more about the KNX IoT protocol:

  * :ref:`knx_iot_overview`
  * :ref:`knx_iot_commissioning`
  * :ref:`knx_iot_group_communication`
  * :ref:`knx_iot_security`
  * :ref:`knx_iot_swu`

* If you want to start configuring the samples:

  * Alternative Thread and KNX commissioning profiles - see :ref:`knx_iot_addon_commissioning`.
  * The power-optimized release build - see the :ref:`knx_iot_light_switch_actuator_sample` and :ref:`knx_iot_light_switch_sensor_sample` pages.
  * :ref:`knx_iot_config`

* If you want to learn how the |addon| integrates the KNX IoT stack, see :ref:`knx_iot_addon`.
* If you want to develop your own application, see :ref:`knx_iot_developing`.
