.. _knx_iot_integration_library:

Integration library
###################

.. contents::
   :local:
   :depth: 2

The integration library under :file:`subsys/knx/` directory adapts the KNX IoT Point API stack to the |NCS| platform and provides the features that applications use to build a KNX IoT device.
This page describes these features.
For an overview of the library source files and how the library fits into the |addon|, see :ref:`knx_iot_addon`.

Device identity
***************

The application describes its device with a ``knx_device_t`` structure, which includes the device identity, the application parameters, the functional blocks with their datapoints, and the optional callbacks.
The samples set the KNX serial number from the :option:`CONFIG_KNX_SERIAL_NUMBER` Kconfig option.
The serial number consists of 12 lowercase hexadecimal characters and starts with the manufacturer ID.
It is also included in the onboarding QR code and the DNS-SD hostname of the device.
With hardcoded commissioning, the device can derive its serial number from the hardware device ID instead (see :ref:`knx_iot_addon_commissioning`).

.. _knx_iot_datapoint_persistence:

Datapoint persistence
*********************

A datapoint value is kept in RAM only, unless the datapoint has a persistence policy set in the ``persist`` member of its definition.
For a persisted datapoint, the integration library performs the following actions:

* Restores the stored value at boot, before the application ``on_init`` callback runs.
  If the datapoint mirrors its value onto another datapoint, the mirror target is restored as well.
* Calls the policy on every value change.
  The policy compares the stored value with the new one and decides whether the new value is written to non-volatile storage.
* Keeps the stored value over a KNX restart, and erases it during a KNX factory reset.
  After a factory reset, the datapoint returns to its default value and the application ``on_write`` callback is called.

The ``knx_persist_always()`` policy stores every change and is suitable for datapoints that change rarely, such as the light state of the :ref:`knx_iot_light_switch_actuator_sample` sample.
Values are stored through the Zephyr settings subsystem.

.. _knx_iot_read_on_init:

Read on init
************

When a commissioned device starts, it sends a group read request for every datapoint whose group object has the Read on Init (I) flag set (see :ref:`knx_iot_group_communication`).
The requests are sent after the device attaches to the network, one every :option:`CONFIG_KNX_READ_ON_INIT_DELAY_MS` milliseconds.

The integration library tracks each of these datapoints until a response arrives.
If some responses are still missing after the :option:`CONFIG_KNX_READ_ON_INIT_RESPONSE_TIMEOUT_MS` timeout, it sends the requests again, up to :option:`CONFIG_KNX_READ_ON_INIT_RETRIES` times.
When the device stops waiting for a datapoint, the library calls the application ``on_init_read`` callback and reports whether a value was received.
While a datapoint is still waiting, ``knx_datapoint_init_read_pending()`` returns ``true``, so the application can show that the state is not known yet.

The stack applies a response only if the group object also has the Update (U) and Write (W) flags set.
Otherwise, the response is ignored, the requests are resent until the retries run out, and ``on_init_read`` reports that no value was received.

.. _knx_iot_software_update:

Software update
***************

The integration library implements the KNX IoT software update (``swu``) functional block on top of the `MCUboot`_ bootloader.
It is enabled with the :option:`CONFIG_KNX_SWU` Kconfig option, which is enabled by default when the application is built with MCUboot.
Without MCUboot, the device rejects every software update block.
For an overview of KNX IoT software update, see :ref:`knx_iot_swu`.
To test a software update with the samples, see :ref:`knx_iot_swu_testing`.

A software update is handled as follows:

#. The Software Update Manager pushes a signed MCUboot image of the application to the ``a/swu`` resource.
   The library writes the received blocks to the secondary slot through the `DFU target`_ library, in buffers of :option:`CONFIG_KNX_SWU_WRITE_BUFFER_SIZE` bytes.
#. The Software Update Manager sends the ``swu/update`` request.
   The device reboots after the deferral time that it requests, but not earlier than :option:`CONFIG_KNX_SWU_APPLY_MIN_DELAY` seconds, so that the response is sent before the reboot.
#. MCUboot verifies the signature of the new image before it installs it, and discards an image that fails the check.
#. After the reboot, the library compares the version of the running image with the version of the requested image.
   It sets ``swu/result`` to success and ``swu/lastupdate`` to ``osv-true`` if they match, or reports a failed update if MCUboot rejected the image.
   In the swap modes, the library also confirms the running image, so that MCUboot does not revert it on the next reset.

The firmware version reported by the device is the version of the running MCUboot image.
The samples set it in their :file:`VERSION` file.
The hardware reference reported by the device (``swu/hwref``) is set with the ``hw_ref`` member of ``knx_identity_t``, as 16 uppercase hexadecimal characters.

Bootloader configuration in the samples
=======================================

The samples enable MCUboot through `Sysbuild`_ in their :file:`sysbuild.conf` file, so every sample variant supports software update.
They use the following configuration:

* The partition layouts are defined in devicetree, in the :file:`dts/knx_iot/` directory.
  Both application slots are placed in the internal non-volatile memory.
* MCUboot runs in the overwrite-only mode and accepts LZMA2-compressed update images, so that the secondary slot fits in the internal non-volatile memory.
  For more information, see `MCUboot image compression`_.
  In this mode, MCUboot copies the new image over the primary slot, and the previous image cannot be restored.
  The swap modes do not support compressed images, so they need a different partition layout with a larger secondary slot, which increases the memory footprint.
* The build signs the application with the MCUboot development key.
  For production, set the ``SB_CONFIG_BOOT_SIGNATURE_KEY_FILE`` sysbuild Kconfig option to your own private key.

Board user interface
********************

The board support under :file:`subsys/ui/` is built when :kconfig:option:`CONFIG_DK_LIBRARY` is enabled.
It maps the device state to the LEDs and the button presses to Thread, KNX, and application actions.
The mapping is described by a layout table, selected with the ``CONFIG_KNX_UI_LAYOUT`` Kconfig choice:

* :option:`CONFIG_KNX_UI_LAYOUT_DK` - The default layout for development kits with four LEDs and four buttons.
  It uses dedicated status LEDs and buttons for Thread and KNX, and two application buttons and LEDs.
* :option:`CONFIG_KNX_UI_LAYOUT_SINGLE_BUTTON_RGB` - The default layout for the nRF54L15 TAG.
  One RGB LED shows the current commissioning stage with different colors, and one button performs the action relevant to that stage.
  The devicetree must provide the ``knx-ui-rgb-led`` alias pointing to a ``leds-group-multicolor`` node, and the ``sw0`` alias for the button.

The application LEDs can show the off, on, blink, and flash modes.
Application LEDs that the selected layout does not provide are ignored.
To support another board user interface, add a layout source file in :file:`subsys/ui/` and an entry for it in the ``CONFIG_KNX_UI_LAYOUT`` Kconfig choice.
