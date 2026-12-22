SET=['adf_setup_track','dsk_setup_track','hfe_setup_track','raw_setup_track','xdf_setup_track','d88_setup_track','dummy_setup_track','da_setup_track']
RD=[s.replace('setup','read') for s in SET]; WR=[s.replace('setup','write') for s in SET]
OPEN='adf_open adfs_open atr_open d81_open dfs_open dsd_open dsk_open dummy_open hfe_open img_open jvc_open mbd_open mgt_open opd_open pc98d88_open pc98fdi_open pc98hdm_open sdu_open sf7_open ssd_open st_open ti99_open trd_open vdk_open xdf_open'.split()
EXTRA={'call_cancellable_fn':[],
 'floppy_handle':['dma_rd_handle','dma_wr_handle'],
 'image_setup_track':SET,'image_read_track':RD,'image_write_track':WR,
 'image_rdata_flux':['bc_rdata_flux','hfe_rdata_flux','dummy_rdata_flux'],
 'try_handler':OPEN,'image_extend':['raw_extend'],
 'disk_read':['usb_disk_read'],'disk_write':['usb_disk_write'],'disk_status':['usb_disk_status'],
 'disk_ioctl':['usb_disk_ioctl'],'disk_initialize':['usb_disk_initialize'],
 'USBH_MSC_Handle':['USBH_USR_UserApplication'],
 'USBH_Process':['USBH_MSC_InterfaceInit','USBH_MSC_ClassRequest','USBH_MSC_Handle','USBH_MSC_InterfaceDeInit','USBH_USR_ManufacturerString']}
ROOTS=['EXC_reset','floppy_main','run_floppy','host_run_empty','eject_menu','menu_wait_button','confirm','handle_errors','call_cancellable_fn','image_paste','display_error']
