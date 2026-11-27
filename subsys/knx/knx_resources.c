/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

/*
 * Device profile registry, generic resource registration and datapoint GET/PUT
 * request handlers. All of this is driven by the registered knx_device_t
 * functional-block/datapoint tables.
 */

#include <knx/knx_device.h>

#include "knx_priv.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>

#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>

#include "oc_api.h"
#include "oc_core_res.h"
#include "oc_helpers.h"
#include "oc_knx_client.h"
#include "oc_knx_fp.h"

LOG_MODULE_REGISTER(knx_resources, LOG_LEVEL_INF);

/* Settings subtree for persisted datapoint values, keyed by datapoint id. */
#define KNX_DP_SETTINGS_PREFIX	 "knx_dp"
#define KNX_DP_SETTINGS_KEY_SIZE sizeof(KNX_DP_SETTINGS_PREFIX "/ffff")

static const knx_device_t *g_device;

/* Number of stored bytes for each datapoint type, or 0 if the type cannot be
 * persisted.
 */
static size_t datapoint_value_size(knx_dpt_kind_t kind)
{
	switch (kind) {
	case KNX_DPT_BOOL:
		return sizeof(bool);
	case KNX_DPT_VALUE_2_UCOUNT:
		return sizeof(uint16_t);
	case KNX_DPT_VALUE_4_COUNT:
		return sizeof(int32_t);
	default:
		return 0;
	}
}

static void datapoint_settings_key(const knx_datapoint_t *dp, char *key, size_t key_size)
{
	(void)snprintf(key, key_size, KNX_DP_SETTINGS_PREFIX "/%04x", dp->id);
}

static int datapoint_store(const knx_datapoint_t *dp)
{
	const size_t size = datapoint_value_size(dp->value.kind);
	char key[KNX_DP_SETTINGS_KEY_SIZE];

	if (size == 0) {
		LOG_ERR("cannot persist %s: unsupported datapoint type %d", dp->path,
			dp->value.kind);
		return -ENOTSUP;
	}

	datapoint_settings_key(dp, key, sizeof(key));

	const int ret = settings_save_one(key, &dp->value.data, size);

	if (ret != 0) {
		LOG_ERR("failed to persist %s: %d", dp->path, ret);
	}

	return ret;
}

knx_persist_action_t knx_persist_always(const knx_datapoint_t *dp,
					const knx_datapoint_value_t *stored_value,
					const knx_datapoint_value_t *new_value)
{
	(void)dp;
	(void)stored_value;
	(void)new_value;

	return KNX_PERSIST_STORE;
}

static inline bool knx_m_value_is(const char *value, size_t value_len, const char *lit)
{
	const size_t lit_len = strlen(lit);

	return value_len == lit_len && memcmp(value, lit, value_len) == 0;
}

void knx_device_register(const knx_device_t *device)
{
	g_device = device;
}

const knx_device_t *knx_device_get(void)
{
	return g_device;
}

knx_datapoint_t *knx_datapoint_by_id(uint16_t id)
{
	if (g_device == NULL) {
		return NULL;
	}

	for (size_t parameter_idx = 0; parameter_idx < g_device->num_parameters; parameter_idx++) {
		if (g_device->parameters[parameter_idx].id == id) {
			return &g_device->parameters[parameter_idx];
		}
	}

	for (size_t fb_idx = 0; fb_idx < g_device->num_functional_blocks; fb_idx++) {
		const knx_functional_block_t *fb = &g_device->functional_blocks[fb_idx];

		for (size_t dp_idx = 0; dp_idx < fb->num_datapoints; dp_idx++) {
			if (fb->datapoints[dp_idx].id == id) {
				return &fb->datapoints[dp_idx];
			}
		}
	}

	return NULL;
}

bool knx_datapoint_init_read_pending(uint16_t id)
{
	const knx_datapoint_t *dp = knx_datapoint_by_id(id);

	return dp != NULL && dp->init_read_pending;
}

int knx_datapoint_get(uint16_t id, knx_datapoint_value_t *value)
{
	if (value == NULL) {
		return -EINVAL;
	}

	const knx_datapoint_t *dp = knx_datapoint_by_id(id);

	if (dp == NULL) {
		return -ENOENT;
	}

	if (dp->value.kind != value->kind) {
		return -EINVAL;
	}

	*value = dp->value;

	return 0;
}

int knx_datapoint_set(uint16_t id, knx_datapoint_value_t value)
{
	knx_datapoint_t *dp = knx_datapoint_by_id(id);

	if (dp == NULL) {
		return -ENOENT;
	}

	if (dp->value.kind != value.kind) {
		return -EINVAL;
	}

	dp->value = value;

	if (dp->persist == NULL) {
		return 0;
	}

	const knx_datapoint_value_t stored = {.kind = dp->value.kind, .data = dp->stored};

	/* A failed write keeps the old stored value, so the next change retries. */
	if (dp->persist(dp, &stored, &value) == KNX_PERSIST_STORE && datapoint_store(dp) == 0) {
		dp->stored = dp->value.data;
	}

	return 0;
}

int knx_datapoint_get_bool(uint16_t id, bool *value)
{
	if (value == NULL) {
		return -EINVAL;
	}

	knx_datapoint_value_t typed_value = {
		.kind = KNX_DPT_BOOL,
	};
	int ret = knx_datapoint_get(id, &typed_value);

	if (ret < 0) {
		return ret;
	}

	*value = typed_value.data.boolean;

	return 0;
}

int knx_datapoint_set_bool(uint16_t id, bool value)
{
	return knx_datapoint_set(id, (knx_datapoint_value_t){
					     .kind = KNX_DPT_BOOL,
					     .data.boolean = value,
				     });
}

int knx_datapoint_get_u16(uint16_t id, uint16_t *value)
{
	if (value == NULL) {
		return -EINVAL;
	}

	knx_datapoint_value_t typed_value = {
		.kind = KNX_DPT_VALUE_2_UCOUNT,
	};
	int ret = knx_datapoint_get(id, &typed_value);

	if (ret < 0) {
		return ret;
	}

	*value = typed_value.data.value_2_ucount;

	return 0;
}

int knx_datapoint_set_u16(uint16_t id, uint16_t value)
{
	return knx_datapoint_set(id, (knx_datapoint_value_t){
					     .kind = KNX_DPT_VALUE_2_UCOUNT,
					     .data.value_2_ucount = value,
				     });
}

int knx_datapoint_get_s32(uint16_t id, int32_t *value)
{
	if (value == NULL) {
		return -EINVAL;
	}

	knx_datapoint_value_t typed_value = {
		.kind = KNX_DPT_VALUE_4_COUNT,
	};
	int ret = knx_datapoint_get(id, &typed_value);

	if (ret < 0) {
		return ret;
	}

	*value = typed_value.data.value_4_count;

	return 0;
}

int knx_datapoint_set_s32(uint16_t id, int32_t value)
{
	return knx_datapoint_set(id, (knx_datapoint_value_t){
					     .kind = KNX_DPT_VALUE_4_COUNT,
					     .data.value_4_count = value,
				     });
}

int knx_datapoint_transmit(uint16_t id)
{
	const knx_datapoint_t *dp = knx_datapoint_by_id(id);

	if (dp == NULL) {
		LOG_ERR("transmit requested for unknown datapoint id 0x%04x", id);
		return -ENOENT;
	}

	if (oc_send_s_mode_mc_or_uc_message(KNX_MULTICAST_SCOPE, dp->path, 'w') < 0) {
		return -ENOTCONN;
	}

	return 0;
}

/* Generic GET for any supported datapoint. user_data is the knx_datapoint_t *.
 */
void knx_get_dp(oc_request_t *request, oc_interface_mask_t interfaces, void *user_data)
{
	(void)interfaces;
	bool error_state = true;

	const knx_datapoint_t *dp = user_data;

	if (dp == NULL) {
		LOG_ERR("GET handler called without datapoint context");
		oc_prepare_no_format_response_no_payload(request, OC_STATUS_NOT_FOUND);
		return;
	}

	LOG_DBG("GET %s", oc_string(request->resource->uri));

	if (!oc_accept_header_is_ok(request, APPLICATION_CBOR)) {
		LOG_ERR("GET %s rejected: unsupported Accept header",
			oc_string(request->resource->uri));
		return;
	}

	if (oc_is_redirected_request_from(request) == 1) {
		LOG_DBG("redirected request %.*s", (int)request->uri_path_len, request->uri_path);
	}

	const oc_device_info_t *const device = oc_core_get_device_info();

	oc_rep_begin_root_object();

	if (oc_query_value_exists(request, "m") != -1) {
		const char *m_value = NULL;
		int m_value_len = -1;
		bool more_query_params;

		/* The iterator returns whether more query parameters follow, so the
		 * last (or only) "m" value is reported together with false.
		 */
		bool wildcard = false;
		oc_init_query_iterator();
		do {
			more_query_params =
				oc_iterate_query_get_values(request, "m", &m_value, &m_value_len);
			if (m_value_len == 1 && m_value[0] == '*') {
				wildcard = true;
				break;
			}
		} while (more_query_params);

		oc_init_query_iterator();
		do {
			more_query_params =
				oc_iterate_query_get_values(request, "m", &m_value, &m_value_len);
			if (m_value_len < 0) {
				break;
			}
			if (knx_m_value_is(m_value, m_value_len, "id") || wildcard) {
				char serial_number[65];

				(void)snprintf(serial_number, 65, "knx://sn.%s%s",
					       device->serialnumber,
					       oc_string(request->resource->uri));
				oc_rep_i_set_text_string(root, 0, serial_number);
				error_state = false;
			}
			if (knx_m_value_is(m_value, m_value_len, "value") || wildcard) {
				switch (dp->value.kind) {
				case KNX_DPT_BOOL:
					oc_rep_text_set_boolean(root, value,
								dp->value.data.boolean);
					error_state = false;
					break;
				case KNX_DPT_VALUE_2_UCOUNT:
					oc_rep_set_uint(root, value, dp->value.data.value_2_ucount);
					error_state = false;
					break;
				case KNX_DPT_VALUE_4_COUNT:
					oc_rep_text_set_int(root, value,
							    dp->value.data.value_4_count);
					error_state = false;
					break;
				default:
					LOG_ERR("GET %s rejected: unsupported datapoint type %d "
						"for value "
						"metadata",
						oc_string(request->resource->uri), dp->value.kind);
					error_state = true;
					break;
				}
			}
			if (knx_m_value_is(m_value, m_value_len, "rt") || wildcard) {
				const char *first_type =
					oc_string_array_get_item(request->resource->types, 0);

				oc_rep_text_set_text_string(root, rt, first_type + 7);
				error_state = false;
			}
			if (knx_m_value_is(m_value, m_value_len, "if") || wildcard) {
				add_all_interface_short_urns_for_a_resource(request->resource);
				error_state = false;
			}
			if (knx_m_value_is(m_value, m_value_len, "dpt") || wildcard) {
				oc_rep_text_set_text_string(root, dpt,
							    oc_string(request->resource->dpt));
				error_state = false;
			}
			if (knx_m_value_is(m_value, m_value_len, "ga") || wildcard) {
				const int index =
					oc_core_find_first_group_object_table_index_from_href(
						oc_string(request->resource->uri));
				if (index > -1) {
					oc_group_object_table_t *got_table_entry =
						oc_core_get_group_object_table_entry(index);
					if (got_table_entry) {
						oc_rep_set_int_array(root, ga, got_table_entry->ga,
								     got_table_entry->ga_len);
					}
				}
				error_state = false;
			}
			if (knx_m_value_is(m_value, m_value_len, "href") || wildcard) {
				oc_rep_text_set_text_string(root, href,
							    oc_string(request->resource->uri));
				error_state = false;
			}

			// Wildcard emits every field once; don't loop over the remaining values.
			if (wildcard) {
				break;
			}
		} while (more_query_params);
	} else {
		switch (dp->value.kind) {
		case KNX_DPT_BOOL:
			oc_rep_i_set_boolean(root, 1, dp->value.data.boolean);
			error_state = false;
			break;
		case KNX_DPT_VALUE_2_UCOUNT:
			oc_rep_i_set_uint(root, 1, dp->value.data.value_2_ucount);
			error_state = false;
			break;
		case KNX_DPT_VALUE_4_COUNT:
			oc_rep_i_set_int(root, 1, dp->value.data.value_4_count);
			error_state = false;
			break;
		default:
			LOG_ERR("GET %s rejected: unsupported datapoint type %d",
				oc_string(request->resource->uri), dp->value.kind);
			error_state = true;
			break;
		}
	}

	oc_rep_end_root_object();

	if (g_err != CborNoError) {
		LOG_ERR("GET %s failed: CBOR encoding error %d", oc_string(request->resource->uri),
			g_err);
		error_state = true;
	}

	LOG_DBG("CBOR encoded payload size %d", oc_rep_get_encoded_payload_size());

	if (error_state) {
		LOG_ERR("GET %s failed: no supported response payload",
			oc_string(request->resource->uri));
		oc_prepare_no_format_response_no_payload(request, OC_STATUS_NOT_FOUND);
	} else {
		oc_prepare_cbor_response(request, OC_STATUS_OK);
	}
}

/* Generic PUT for any supported writable datapoint. user_data is the
 * knx_datapoint_t *. Applies the value, notifies the device, and if the
 * datapoint declares a mirror target copies the value onto it and announces
 * it (e.g. an actuator reflecting control onto its status output).
 */
void knx_put_dp(oc_request_t *request, oc_interface_mask_t interfaces, void *user_data)
{
	bool error_state = true;
	/* Writable via a logical input (if.i, functional-block datapoints) or a
	 * parameter (if.p, e.g. the global test parameter).
	 */
	bool is_input_datapoint = interfaces & (OC_IF_I | OC_IF_P);
	const oc_rep_t *rep = request->request_payload;

	knx_datapoint_t *dp = user_data;

	if (dp == NULL) {
		LOG_ERR("PUT handler called without datapoint context");
		oc_prepare_no_format_response_no_payload(request, OC_STATUS_NOT_FOUND);
		return;
	}

	LOG_DBG("PUT %s", oc_string(request->resource->uri));

	if (oc_is_redirected_request_from(request) == 1) {
		is_input_datapoint = true;
		LOG_DBG("redirected request %.*s", (int)request->uri_path_len, request->uri_path);
	}

	while (rep) {
		if (rep->iname == 1) {
			if (!is_input_datapoint) {
				LOG_ERR("PUT %s rejected: datapoint is not writable",
					oc_string(request->resource->uri));
				oc_prepare_no_format_response_no_payload(
					request, OC_STATUS_METHOD_NOT_ALLOWED);
				return;
			}

			knx_datapoint_value_t value = {
				.kind = dp->value.kind,
			};

			switch (dp->value.kind) {
			case KNX_DPT_BOOL:
				if (rep->type != OC_REP_BOOL) {
					LOG_ERR("PUT %s rejected: expected boolean payload, got "
						"type %d",
						oc_string(request->resource->uri), rep->type);
					oc_prepare_no_format_response_no_payload(
						request, OC_STATUS_BAD_REQUEST);
					return;
				}
				value.data.boolean = rep->value.boolean;
				break;
			case KNX_DPT_VALUE_2_UCOUNT:
				if (rep->type != OC_REP_INT || rep->value.integer < 0 ||
				    rep->value.integer > UINT16_MAX) {
					LOG_ERR("PUT %s rejected: expected an integer from 0 to %u",
						oc_string(request->resource->uri), UINT16_MAX);
					oc_prepare_no_format_response_no_payload(
						request, OC_STATUS_BAD_REQUEST);
					return;
				}
				value.data.value_2_ucount = (uint16_t)rep->value.integer;
				break;
			case KNX_DPT_VALUE_4_COUNT:
				if (rep->type != OC_REP_INT || rep->value.integer < INT32_MIN ||
				    rep->value.integer > INT32_MAX) {
					LOG_ERR("PUT %s rejected: expected a signed 32-bit integer",
						oc_string(request->resource->uri));
					oc_prepare_no_format_response_no_payload(
						request, OC_STATUS_BAD_REQUEST);
					return;
				}
				value.data.value_4_count = (int32_t)rep->value.integer;
				break;
			default:
				LOG_ERR("PUT %s rejected: unsupported datapoint type %d",
					oc_string(request->resource->uri), dp->value.kind);
				oc_prepare_no_format_response_no_payload(request,
									 OC_STATUS_BAD_REQUEST);
				return;
			}

			const int ret = knx_datapoint_set(dp->id, value);

			if (ret < 0) {
				LOG_ERR("PUT %s failed: datapoint set returned %d",
					oc_string(request->resource->uri), ret);
				oc_prepare_no_format_response_no_payload(request,
									 OC_STATUS_BAD_REQUEST);
				return;
			}

#if defined(CONFIG_KNXIOT_CLIENT)
			knx_init_read_finish(dp, true);
#endif

			if (g_device->on_write != NULL) {
				g_device->on_write(dp);
			}

			error_state = false;
			switch (value.kind) {
			case KNX_DPT_BOOL:
				LOG_DBG("set %s to %d", oc_string(request->resource->uri),
					value.data.boolean);
				break;
			case KNX_DPT_VALUE_2_UCOUNT:
				LOG_INF("set %s to %u", oc_string(request->resource->uri),
					value.data.value_2_ucount);
				break;
			case KNX_DPT_VALUE_4_COUNT:
				LOG_INF("set %s to %" PRId32, oc_string(request->resource->uri),
					value.data.value_4_count);
				break;
			default:
				break;
			}
			break;
		} else {
			LOG_WRN("PUT %s ignored unsupported CBOR key %d",
				oc_string(request->resource->uri), rep->iname);
		}
		rep = rep->next;
	}

	if (!error_state) {
		if (dp->mirror_to != KNX_DP_NONE) {
			knx_datapoint_t *mirror = knx_datapoint_by_id((uint16_t)dp->mirror_to);

			if (mirror != NULL) {
				knx_datapoint_value_t value = {
					.kind = mirror->value.kind,
				};

				if (knx_datapoint_get(dp->id, &value) == 0 &&
				    knx_datapoint_set(mirror->id, value) == 0) {
					LOG_DBG("announce status %s", mirror->path);
					oc_send_s_mode_mc_or_uc_message(KNX_MULTICAST_SCOPE,
									mirror->path, 'w');
				} else {
					LOG_ERR("PUT %s failed: could not mirror value to "
						"datapoint id "
						"0x%04x",
						oc_string(request->resource->uri), mirror->id);
				}
			} else {
				LOG_ERR("PUT %s failed: mirror target id 0x%04x not found",
					oc_string(request->resource->uri), (uint16_t)dp->mirror_to);
			}
		}

		oc_prepare_no_format_response_no_payload(request, OC_STATUS_CHANGED);
		return;
	}

	LOG_ERR("PUT %s failed: no supported payload value found",
		oc_string(request->resource->uri));
	oc_prepare_no_format_response_no_payload(request, OC_STATUS_BAD_REQUEST);
}

static void register_datapoint_resource(knx_datapoint_t *dp,
					const knx_functional_block_t *functional_block)
{
	oc_resource_t *resource = oc_new_resource(dp->path, 1);

	if (resource == NULL) {
		LOG_ERR("oc_new_resource() failed for %s", dp->path);
		return;
	}

	oc_resource_bind_resource_type(resource, dp->dpa);
	oc_resource_bind_dpt(resource, dp->dpt);
	oc_resource_bind_content_type(resource, APPLICATION_CBOR, CONTENT_NONE);
	oc_resource_set_properties(resource, dp->properties);

	if (functional_block != NULL) {
		oc_resource_set_functional_block_data(resource, functional_block->number,
						      functional_block->instance,
						      functional_block->num_datapoints);
	}

	if (dp->methods & KNX_DP_GET) {
		oc_resource_set_request_handler(resource, COAP_GET, knx_get_dp, dp, dp->get_acl,
						dp->get_iface);
	}
	if (dp->methods & KNX_DP_PUT) {
		oc_resource_set_request_handler(resource, COAP_PUT, knx_put_dp, dp, dp->put_acl,
						dp->put_iface);
	}

	if (!oc_add_resource(resource)) {
		LOG_ERR("oc_add_resource() failed for %s", dp->path);
		(void)oc_delete_resource(resource);
	}
}

void register_resources(void)
{
	if (g_device == NULL) {
		LOG_ERR("register_resources: no device registered");
		return;
	}

	for (size_t parameter_idx = 0; parameter_idx < g_device->num_parameters; parameter_idx++) {
		register_datapoint_resource(&g_device->parameters[parameter_idx], NULL);
	}

	for (size_t fb_idx = 0; fb_idx < g_device->num_functional_blocks; fb_idx++) {
		const knx_functional_block_t *fb = &g_device->functional_blocks[fb_idx];

		for (size_t dp_idx = 0; dp_idx < fb->num_datapoints; dp_idx++) {
			register_datapoint_resource(&fb->datapoints[dp_idx], fb);
		}
	}
}

void knx_datapoint_for_each(void (*visit)(knx_datapoint_t *dp))
{
	for (size_t parameter_idx = 0; parameter_idx < g_device->num_parameters; parameter_idx++) {
		visit(&g_device->parameters[parameter_idx]);
	}

	for (size_t fb_idx = 0; fb_idx < g_device->num_functional_blocks; fb_idx++) {
		const knx_functional_block_t *fb = &g_device->functional_blocks[fb_idx];

		for (size_t dp_idx = 0; dp_idx < fb->num_datapoints; dp_idx++) {
			visit(&fb->datapoints[dp_idx]);
		}
	}
}

/* Assigns the default value directly, bypassing the persistence policy. */
static void reset_datapoint(knx_datapoint_t *dp)
{
	switch (dp->value.kind) {
	case KNX_DPT_BOOL:
		dp->value.data.boolean = false;
		break;
	case KNX_DPT_VALUE_2_UCOUNT:
		dp->value.data.value_2_ucount = 0;
		break;
	case KNX_DPT_VALUE_4_COUNT:
		dp->value.data.value_4_count = 0;
		break;
	default:
		break;
	}
}

/* Copies a persisted value onto its mirror target without announcing it. */
static void sync_mirror(const knx_datapoint_t *dp)
{
	if (dp->mirror_to == KNX_DP_NONE) {
		return;
	}

	knx_datapoint_t *mirror = knx_datapoint_by_id((uint16_t)dp->mirror_to);

	if (mirror == NULL || mirror->value.kind != dp->value.kind) {
		LOG_ERR("cannot mirror %s onto datapoint id 0x%04x", dp->path,
			(uint16_t)dp->mirror_to);
		return;
	}

	mirror->value = dp->value;
}

static void restore_datapoint(knx_datapoint_t *dp)
{
	const size_t size = datapoint_value_size(dp->value.kind);
	knx_datapoint_data_t data = {0};
	char key[KNX_DP_SETTINGS_KEY_SIZE];

	datapoint_settings_key(dp, key, sizeof(key));

	const ssize_t ret = settings_load_one(key, &data, sizeof(data));

	if (ret == 0) {
		return;
	}

	if (ret < 0 || (size_t)ret != size) {
		LOG_ERR("ignoring stored value of %s: %d", dp->path, (int)ret);
		return;
	}

	dp->value.data = data;
	sync_mirror(dp);
	LOG_DBG("restored %s", dp->path);
}

static void load_datapoint(knx_datapoint_t *dp)
{
	if (dp->persist == NULL) {
		return;
	}

	restore_datapoint(dp);
	dp->stored = dp->value.data;
}

void knx_datapoints_load(void)
{
	if (g_device == NULL) {
		LOG_ERR("datapoint load called before KNX device registration");
		return;
	}

	knx_datapoint_for_each(load_datapoint);
}

static void factory_reset_datapoint(knx_datapoint_t *dp)
{
	if (dp->persist == NULL) {
		return;
	}

	char key[KNX_DP_SETTINGS_KEY_SIZE];

	datapoint_settings_key(dp, key, sizeof(key));

	const int ret = settings_delete(key);

	reset_datapoint(dp);
	if (ret == 0) {
		dp->stored = dp->value.data;
	} else {
		LOG_ERR("failed to erase stored value of %s: %d", dp->path, ret);
	}
	sync_mirror(dp);

	if (g_device->on_write != NULL) {
		g_device->on_write(dp);
	}
}

void knx_datapoints_factory_reset(void)
{
	if (g_device == NULL) {
		LOG_ERR("datapoint factory reset called before KNX device registration");
		return;
	}

	knx_datapoint_for_each(factory_reset_datapoint);

#if defined(CONFIG_KNXIOT_CLIENT)
	knx_init_read_cancel();
#endif
}

static void restart_datapoint(knx_datapoint_t *dp)
{
	if (dp->persist == NULL) {
		reset_datapoint(dp);
	}
}

static void restart_sync_mirror(knx_datapoint_t *dp)
{
	if (dp->persist != NULL) {
		sync_mirror(dp);
	}
}

void knx_restart_handler(void *data)
{
	(void)data;

	if (g_device == NULL) {
		LOG_ERR("restart handler called before KNX device registration");
		return;
	}

	knx_datapoint_for_each(restart_datapoint);
	knx_datapoint_for_each(restart_sync_mirror);
}
