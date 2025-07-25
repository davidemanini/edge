project('edge', 'c')


subdir('src')

subdir('protocols')
dep = [client_protos]

dep += dependency('wayland-client')





executable('edge', src_c,
	   dependencies : dep
	   )
