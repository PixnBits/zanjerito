module github.com/PixnBits/zanjerito

go 1.26.0

toolchain go1.27.5

require (
	github.com/eclipse/paho.mqtt.golang v1.5.1
	github.com/warthog618/go-gpiocdev v0.9.1
)

require (
	github.com/gorilla/websocket v1.5.4-0.20240701034025-d67f41855da4 // indirect
	golang.org/x/net v0.64.0 // indirect
	golang.org/x/sync v0.17.0 // indirect
	golang.org/x/sys v0.50.0 // indirect
)

godebug (
	multipathtcp=0
	tlsmlkem=0
)
