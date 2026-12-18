.. _knx_iot_certification:

Certification
#############

.. contents::
   :local:
   :depth: 2

This page summarizes what are KNX and KNX IoT certification, how they are organized, and how manufacturers move from development to a certified product.
It focuses on aspects that matter when you build devices with the |addon|.
For the official description and checklists, see the `KNX IoT certification introduction`_ and `KNX IoT certification process`_ on the KNX Association website, and KNX Standard Volume 5 (*KNX Certification of Products — Procedure*) from `KNX Association`_.

What is KNX certification
***************************

KNX certification is the process by which the KNX Association confirms that a manufacturer and its products meet the KNX rules for quality, safety, and interoperability.
Only KNX members can certify products and market them with KNX branding.

Certification covers consistent manufacturing quality (typically ISO 9001), and compliance with KNX specification including communication behavior, device functionality, parameters handling, system robustness and interoperability with other certified KNX devices.
The outcome for a successful product is listing in the `KNX Certified Devices`_ database and permission to use the KNX logo on that product.

How the process works
*********************

KNX certification process consists of the three phases:

1. Registration
#. Testing
#. Certification

Registration
============

You register the stack and/or product in the KNX manufacturer portal and provide technical data such as hardware, software, functional blocks, communication objects, and how the device is built and documented.

Testing
=======

An accredited KNX test lab (ATL) executes the required test suites, reviews traces and documentation, and reports results together with any non-conformities.
For some KNX IoT stack and router tests until the end of 2027, the KNX Association itself will perform the testing.

Pre-testing is not a mandatory step in the official certification procedure.
You can go straight to formal testing once registration is complete.
In practice, manufacturers are encouraged to run their own checks first, using KNX specifications and tools such as :ref:`knx_iot_tools_eitt`, so protocol and interworking issues are found before accredited testing.
That reduces failed lab runs, cost, and time.

Certification
=============

After all required tests pass, the KNX Association approves the certification.
The manufacturer may then use KNX logo for that product and publish it as a certified KNX device.

Certification types for KNX IoT
*******************************

KNX IoT certification distinguishes stack (platform) certification and application certification.
To certify your product, you need to pass both certifications.

Stack (platform) certification
==============================

Stack certification targets the KNX IoT Point API stack port: protocol behavior, mandatory resources, and security flows from the application layer down through the chosen communication stack.
It does not certify your product-specific application logic.

Each certification covers one exact combination of:

* Hardware platform (for example nRF54L SoC)
* Operating system (for example Zephyr or FreeRTOS)
* Communication medium (for example Thread, Wi-Fi or Ethernet)

Products that reuse a certified stack can rely on that certificate during product certification instead of re-proving the whole stack.

Application certification
=========================

Application certification covers the complete device you ship: the application functional blocks, parameters, marking, documentation, and interworking with other KNX devices.
It assumes the device runs on a already certified KNX IoT stack for the same hardware, OS, and medium.

Testing is performed by an accredited KNX test lab (ATL) using interworking tests defined in KNX Specifications Volume 5.
You typically submit production-representative devices (commonly two units) with final labeling and documentation.

Certification by product type
*****************************

The certification path depends on the product type:

* End Device, such as a sensor or an actuator - The stack and the application are certified separately.
* System Component, such as a KNX IoT router - The stack and the application are certified together as a single unit.

For more details, see the `KNX IoT certification process`_ on the KNX Association website.

Compliance status with the |addon|
**********************************

Nordic Semiconductor has passed an internal KNX IoT compliance verification of the |addon| using :ref:`knx_iot_tools_eitt` and the :ref:`knx_iot_certification_sample` firmware.

.. important::

   This activity is not the same as formal KNX product or stack certification.
   Nordic Semiconductor has not submitted the |addon| through the official KNX registration and approval process, so the add-on has no KNX certificate, and you cannot use these results as proof of stack certification.
   To certify an End Device built with the |addon|, you must first obtain a stack certification for your hardware platform, operating system, and communication medium.
   The following results document self-tested compliance only.

Based on that internal testing, the integrated KNX IoT stack |knx-iot_version| port targeting nRF54L SoC Family and Thread communication medium is considered compliant with the executed test cases.
The following table lists the test cases that were executed and their results:

.. note::

   The results refer to EITT template version **V40** of **8/10/5 — KNX IoT Point API Tests**.
   A newer template revision can add, rename, or retire test cases.

.. include:: /includes/certification_eitt_test_cases.txt
