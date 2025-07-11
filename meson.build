project('edge', 'c')


subdir('src')

subdir('protocols')
dep = [client_protos]

dep += dependency('wayland-egl')
dep += dependency('egl')
dep += dependency('glesv2')





executable('edge', src_c,
	   dependencies : dep
	   )
