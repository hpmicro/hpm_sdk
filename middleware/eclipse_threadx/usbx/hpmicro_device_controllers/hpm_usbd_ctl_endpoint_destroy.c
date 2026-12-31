/*
 * Copyright (c) 2023,2026 HPMicro
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

/**************************************************************************/
/**************************************************************************/
/**                                                                       */
/** USBX Component                                                        */
/**                                                                       */
/**   HPM USB Controller Driver                                           */
/**                                                                       */
/**************************************************************************/
/**************************************************************************/

/* Include necessary system files.  */

#include "ux_api.h"
#include "hpm_usbd_ctl.h"
#include "ux_device_stack.h"

/**************************************************************************/
/*                                                                        */
/*  FUNCTION                                               RELEASE        */
/*                                                                        */
/*    _hpm_usbd_endpoint_destroy                          PORTABLE C      */
/*                                                           6.1          */
/*  AUTHOR                                                                */
/*                                                                        */
/*    Zihan Xu, Hpmicro                                                   */
/*                                                                        */
/*  DESCRIPTION                                                           */
/*                                                                        */
/*    This function will destroy a physical endpoint.                     */
/*                                                                        */
/*  INPUT                                                                 */
/*                                                                        */
/*    hpm_usbd                              Pointer to device controller  */
/*    endpoint                              Pointer to endpoint container */
/*                                                                        */
/*  OUTPUT                                                                */
/*                                                                        */
/*    Completion Status                                                   */
/*                                                                        */
/*  CALLS                                                                 */
/*                                                                        */
/*    USB_DeviceDeinitEndpoint              Deactivate endpoint           */
/*                                                                        */
/*  CALLED BY                                                             */
/*                                                                        */
/*    HPM USB Controller Driver                                           */
/*                                                                        */
/*  RELEASE HISTORY                                                       */
/*                                                                        */
/*    DATE              NAME                      DESCRIPTION             */
/*                                                                        */
/*  04-13-2023        Zihan Xu                 Initial Version 6.1        */
/*                                                                        */
/**************************************************************************/
UINT _hpm_usbd_endpoint_destroy(HPM_USBD_CONTROLLER *hpm_usbd, UX_SLAVE_ENDPOINT *endpoint)
{
    UX_INTERRUPT_SAVE_AREA
    ULONG endpoint_index;
    ULONG endpoint_address;
    uint32_t complete_mask;
    HPM_ENDPT_T *hpm_endpt;

    endpoint_address = endpoint->ux_slave_endpoint_descriptor.bEndpointAddress;
    endpoint_index = endpoint_address & ~UX_ENDPOINT_DIRECTION;
    if (endpoint_index >= USB_EP_NUM) {
        return UX_INVALID_PARAMETER;
    }

    hpm_endpt = (endpoint_address & UX_ENDPOINT_DIRECTION) ?
                &hpm_usbd->hpm_endpt_in[endpoint_index] : &hpm_usbd->hpm_endpt_out[endpoint_index];
    complete_mask = 1UL << (endpoint_index + ((endpoint_address & UX_ENDPOINT_DIRECTION) ? 16U : 0U));

    /* Prevent completion callbacks while the endpoint is being released. */
    UX_DISABLE

    /* Stop hardware transfers before clearing the software endpoint. */
    usb_device_edpt_close(hpm_usbd->handle, endpoint_address);
    usb_device_clear_edpt_complete_status(hpm_usbd->handle, complete_mask);

    hpm_endpt->endpt_status = HPM_DCI_ED_STATUS_UNUSED;
    hpm_endpt->ux_endpt = UX_NULL;

    UX_RESTORE

    /* This function never fails.  */
    return UX_SUCCESS;
}
