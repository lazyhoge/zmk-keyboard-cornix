/*
 * Constants for the cornix host map and behaviors.
 *
 * OS values come from <dt-bindings/zmk/oskey.h> (OS_WIN, OS_MAC, OS_LIN).
 */

#pragma once

/* Symbol layout the host is configured for. */
#define HOST_US 0
#define HOST_JIS 1

/* First parameter of &host_sel. */
#define HOST_OS 0         /* override the OS of the current host; param2 = OS_* */
#define HOST_LAYOUT_TOG 1 /* toggle US/JIS for the current host; param2 unused */
#define HOST_AUTO 2       /* drop both overrides of the current host; param2 unused */
