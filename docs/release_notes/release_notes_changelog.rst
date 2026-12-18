.. _release_notes_changelog:

Changelog for |addon| v0.7.99
#############################

The most relevant changes that are present on the main branch of the |addon|, as compared to the latest release, are tracked in this file.

.. note::
   This file is a work in progress and might not cover all relevant changes.

Changelog
*********

Added:

   * KNX IoT software update with the MCUboot bootloader (:option:`CONFIG_KNX_SWU`).
     For more information, see :ref:`knx_iot_swu` and :ref:`knx_iot_software_update`.
   * The :ref:`knx_iot_tools` page under Developing, listing ETS, EITT, the KNX IoT Point API Configuration Client, and Thread tools used with the add-on.
   * The :ref:`knx_iot_certification` overview page, covering KNX certification, the certification process, and stack versus product certification for KNX IoT.
   * The :ref:`knx_iot_swu` overview page, describing software update modes, the KNX firmware package, SWU resources, and the update flow.
   * The :file:`scripts/make_knxfwp.py` script, which creates KNX firmware packages (:file:`.knxfwp`) for testing software update with the KNX IoT Point API Configuration Client during development.
   * MCUboot to all variants of the :ref:`knx_iot_samples`, in the overwrite-only mode with LZMA2-compressed update images.
     The partition layouts are defined in devicetree in the :file:`dts/knx_iot/` directory.
   * The :option:`CONFIG_KNX_THREAD_AUTOSTART_COMMISSIONED` Kconfig option, which starts Thread on boot when a dataset is stored and :kconfig:option:`CONFIG_OPENTHREAD_MANUAL_START` is enabled.
     The :file:`samples/common/overlay-thread-otshell.conf` overlay enables it.
   * The optional ``hw_ref`` member of ``knx_identity_t``, which sets the hardware reference reported by the software update functional block (``swu/hwref``).

Updated:

   * Documentation for commissioning and security to describe the Management Client (MaC) role independently of ETS.
   * The :ref:`knx_iot_quickstart` guide with Configuration Client commissioning tabs and the :ref:`knx_iot_swu_testing` procedure for updating a sample over KNX IoT software update.
   * The KNX IoT Point API stack to a newer revision.
     For information about adapting applications, see the :ref:`KNX IoT migration guide <knx_iot_migration>`.
   * The firmware version reported by the samples is now taken from the :file:`VERSION` file of each sample, so it matches the MCUboot image version.
   * The ``knx-verbose-logging`` snippet must now be applied to the application image only, for example with ``-Dlight_switch_actuator_SNIPPET=knx-verbose-logging``.
     A snippet passed with ``-S`` is also applied to MCUboot.
   * The ``knx-verbose-logging`` snippet now enables link time optimization on the nRF54LC10 DK.
   * Reduced the memory usage of the :ref:`knx_iot_samples`.
     Compared to v0.7.0, the application images use 31 to 39 KB less flash memory and 21 to 28 KB less RAM, depending on the sample and the build type.
     For the current values, see :ref:`knx_iot_memory`.
     The reduction comes from the following changes:

     * The |addon| no longer implies the :kconfig:option:`CONFIG_NETWORKING` and :kconfig:option:`CONFIG_POSIX_API` Kconfig options.
       The KNX IoT stack uses the OpenThread UDP API directly, so the Zephyr networking stack and the POSIX API are not needed.
     * Reduced the stack sizes of the KNX, shell, and logging threads in the samples.

   * The |addon| no longer overrides the :kconfig:option:`CONFIG_OPENTHREAD_IP6_MAX_EXT_MCAST_ADDRS` Kconfig option.
     The KNX IoT stack sizes it from the maximum number of group IDs.
   * The SPAKE2+ record generator script (:file:`scripts/gen_spake_record.py`) no longer depends on the KNX IoT stack sources.
   * Renamed the ``CONFIG_KNX_ETS_COMMISSIONING`` Kconfig option to :option:`CONFIG_KNX_MAC_COMMISSIONING`.
     For more information, see the :ref:`KNX IoT migration guide <knx_iot_migration>`.
