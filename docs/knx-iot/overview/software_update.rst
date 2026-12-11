.. _knx_iot_swu:

Software update
###############

.. contents::
   :local:
   :depth: 2

KNX IoT defines a standard way to update the software of a device over the network.
A tool called the Software Update Manager, such as :ref:`ETS <knx_iot_tools_ets>` or the `KNX IoT Point API Configuration Client`_, sends the new software to the device and tells it when to install it.
The device handles the update in its software update (SWU) functional block, which provides a set of ``swu`` resources for this purpose.
A KNX IoT device must implement the SWU functional block, unless it provides another software update mechanism.
This page explains how a KNX IoT software update works.
To update one of the :ref:`knx_iot_samples`, see :ref:`knx_iot_swu_testing`.
For more information, see the `KNX IoT documentation`_ and the `KNX firmware update documentation`_.

.. note::
   For how the |addon| implements software update with the MCUboot bootloader, including the Kconfig options, see :ref:`knx_iot_software_update`.

Update modes
************

KNX IoT defines the following two software download modes:

* PUSH - The Software Update Manager writes the software package to the ``a/swu`` resource of the device, block by block.
* PULL - The Software Update Manager configures the device with the URL of a software update server, and the device downloads the package itself.

The |addon| supports only the PUSH mode.

Software package
****************

A software package contains the software image for the device, together with the information that the device needs to check that the image is authentic and intact.
The device must verify the package before it applies it.

With the |addon|, the software image is the signed application image, :file:`zephyr.signed.bin`.
The build signs it with the MCUboot signing key, and MCUboot checks the signature before it installs the image.

The Software Update Manager also uses a package description to check that the package fits the device before it starts the transfer.

.. _knx_iot_swu_package:

KNX firmware package
====================

ETS and the `KNX IoT Point API Configuration Client`_ take the software package as a KNX firmware package (:file:`.knxfwp`).
For the package format, see the `KNX firmware package file format specification`_.
ETS accepts only packages with a signed manifest.
For how to create and sign a package for ETS, see the `KNX firmware update documentation`_.

With the |addon|, the software image in the package is the :file:`zephyr.signed.bin` file of the application.
The hardware reference of the package must match the ``hw_ref`` member of ``knx_identity_t``, and its version is the version from the :file:`VERSION` file of the application.

The samples use the following manufacturer IDs and hardware references:

.. list-table::
   :header-rows: 1
   :widths: auto

   * - Sample
     - ``ProviderId``
     - ``HardwareReference``
   * - :ref:`knx_iot_light_switch_actuator_sample` and :ref:`knx_iot_light_switch_sensor_sample`
     - ``250``
     - ``00FA000102030405``
   * - :ref:`knx_iot_certification_sample`
     - ``667``
     - ``029B000000000000``

To create a KNX firmware package for testing with the `KNX IoT Point API Configuration Client`_, use the :file:`scripts/make_knxfwp.py` script of the |addon|.
The script writes the manifest, calculates the hash of the software image, and packs both into a :file:`.knxfwp` file.
Its defaults match the light switch samples.
For the certification sample, set the manufacturer ID and the hardware reference with the ``--provider-id`` and ``--hardware-reference`` options, with ``<new_version>`` replaced by the version from the :file:`VERSION` file of the sample:

.. code-block:: console

   python3 scripts/make_knxfwp.py build/certification/certification/zephyr/zephyr.signed.bin \
     build/certification.knxfwp <new_version> --provider-id 667 --hardware-reference 029B000000000000

.. caution::
   The :file:`scripts/make_knxfwp.py` script is intended for testing and development only.
   It creates an unsigned package with development default values.
   Do not use it to create software packages for production devices.

SWU resources
*************

The device exposes the following SWU resources:

.. list-table::
   :header-rows: 1
   :widths: auto

   * - Resource
     - Description
   * - ``a/swu``
     - Receives the software package blocks in the PUSH mode.
       The first block also announces the total size of the package.
   * - ``swu/update``
     - Starts applying a downloaded package after a deferral time in seconds.
   * - ``swu/state``
     - The state of the update: idle (0), downloading (1), downloaded (2), or updating (3).
   * - ``swu/result``
     - The result of the last download or update, for example, success (1), unsupported package type (6), or software update failed (8).
   * - ``swu/pkgbytes``
     - The number of package bytes received so far.
   * - ``swu/pkgname`` and ``swu/pkgv``
     - The name and the version of the downloaded package.
   * - ``swu/hwref``
     - The hardware reference of the device.
       The Software Update Manager compares it with the hardware references of the package.
   * - ``swu/lastupdate``
     - The time of the last software update.
       A device without a real-time clock reports ``osv-true`` instead.
   * - ``swu/method`` and ``swu/protocol``
     - The supported update method and download protocols.

The version of the running software is reported by the ``dev/fwv`` resource.
All SWU resources are protected with OSCORE, like the other management resources of the device.

Update flow
***********

A software update in the PUSH mode consists of the following steps:

#. The Software Update Manager reads the hardware reference (``swu/hwref``) and the software version (``dev/fwv``) of the device and checks that the package applies to it.
#. The Software Update Manager writes the package to ``a/swu`` in blocks.
   With the first block, the device checks that the package is an MCUboot image and sets ``swu/state`` to downloading.
   After the last block, it sets ``swu/state`` to downloaded and reports the package version in ``swu/pkgv``.
#. The Software Update Manager writes a deferral time to ``swu/update``.
   After this time, the device reboots to apply the update.
#. MCUboot verifies the signature of the new image and installs it.
   If the check fails, MCUboot discards the image and the previous image keeps running.
#. After the reboot, the device sets ``swu/result`` and reports the new version in ``dev/fwv``.
   The Software Update Manager reads back ``dev/fwv`` to confirm that the update was applied.

If a download fails, the device discards the received data, sets ``swu/result`` to the reason of the failure, and returns to the idle state.
