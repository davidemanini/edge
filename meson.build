project('layer-shell', 'c')

src_c = files(
  'egl_common.c',
  'log.c',
  'list.c',
  'main.c',
  'util-time.c',
  'options.c',
  'ipc-client.c',
)

wayland_client = dependency('wayland-client')


wayland_scanner = find_program('wayland-scanner')
wayland_scanner_code = generator(
	wayland_scanner,
	output: '@BASENAME@-protocol.c',
	arguments: ['private-code', '@INPUT@', '@OUTPUT@'],
)
wayland_scanner_client = generator(
	wayland_scanner,
	output: '@BASENAME@-client-protocol.h',
	arguments: ['client-header', '@INPUT@', '@OUTPUT@'],
)


client_protocols = [
    ['wlr-layer-shell-unstable-v1.xml'],
    ['xdg-shell.xml'],
    ['wlr-virtual-pointer-unstable-v1.xml'],
    ['xdg-output-unstable-v1.xml'],
]

client_protos_src = []
client_protos_headers = []



foreach p : client_protocols
	xml = join_paths(p)
	client_protos_src += wayland_scanner_code.process(xml)
	client_protos_headers += wayland_scanner_client.process(xml)
endforeach
lib_client_protos = static_library(
	'client_protos',
	client_protos_src + client_protos_headers,
	dependencies: [wayland_client]
)

  

client_protos = declare_dependency(
	link_with: lib_client_protos,
	sources: client_protos_headers,
)



# wl_dep = dependency('wayland-client')
# wl_server = dependency('wayland-server')
# wl_egl = dependency('wayland-egl')
# wl_cursor = dependency('wayland-cursor')
# EGL = dependency('EGL')
# OpenGL = dependency('OpenGL')
# GLES = dependency('GLESv2')
# GLESv1_CM = dependency('GLESv1_CM')

# dep = dependency([
# 		  'wayland-server',
# 		 'wayland-egl',
# 		 'wayland-cursor',
# 		 'EGL',
# 		 'OpenGL',
# 		 'GLESv2',
# 		 'GLESv1_CM'
# 		 ]
# 		)

dep = [client_protos]
dep += dependency('wayland-server')
dep += dependency('wayland-egl')
dep += dependency('wayland-cursor')
dep += dependency('egl')
dep += dependency('OpenGL')
dep += dependency('glesv2')
dep += dependency('glesv1_cm')





executable('edge', src_c,
	   dependencies : dep
	   )
