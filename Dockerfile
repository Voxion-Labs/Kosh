# Stage 1: Compile C11 modules to WebAssembly via Emscripten
FROM emscripten/emsdk:latest AS wasm-builder

WORKDIR /build

COPY Makefile ./
COPY include ./include
COPY src ./src

RUN make build-wasm

# Stage 2: Build templates, minified assets, and static Go server binary
FROM golang:alpine AS go-builder

WORKDIR /build

COPY go.mod main.go build.go ./
COPY templates ./templates
COPY public ./public
COPY --from=wasm-builder /build/public/kosh.js /build/public/kosh.wasm ./public/

RUN go run build.go
RUN CGO_ENABLED=0 go build -ldflags="-s -w" -o server main.go

# Stage 3: Minimal runtime image
FROM alpine:latest

WORKDIR /app

RUN apk --no-cache add ca-certificates curl

COPY --from=go-builder /build/server ./server
COPY --from=go-builder /build/public ./public

EXPOSE 8080

CMD ["./server"]
