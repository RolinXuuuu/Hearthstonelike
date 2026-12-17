package main

import (
	"context"
	"errors"
	"flag"
	"log"
	"net/http"
	"os"
	"os/signal"
	"syscall"
	"time"
)

func main() {
	config := flag.String("config", "config", "card configuration directory")
	database := flag.String("db", "player-data/players.db", "player database")
	exchange := flag.String("exchange", "player-exchange", "private directory shared with the battle server")
	addr := flag.String("listen", "127.0.0.1:9073", "HTTP listen address")
	flag.Parse()
	if _, err := os.Stat(*config); *config == "config" && os.IsNotExist(err) {
		*config = "content/config"
	}
	s, err := openService(*config, *database, *exchange)
	if err != nil {
		log.Fatal(err)
	}
	defer s.close()
	api := &http.Server{Addr: *addr, Handler: s.handler(), ReadTimeout: 8 * time.Second, WriteTimeout: 12 * time.Second, IdleTimeout: time.Minute, MaxHeaderBytes: 16384}
	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer stop()
	go func() {
		log.Printf("ember_player listening on %s", *addr)
		if err := api.ListenAndServe(); !errors.Is(err, http.ErrServerClosed) {
			log.Fatal(err)
		}
	}()
	importerDone := make(chan struct{})
	go func() {
		defer close(importerDone)
		tick := time.NewTicker(time.Second)
		defer tick.Stop()
		retries := make(map[string]retry)
		for {
			s.drain(ctx, retries)
			select {
			case <-ctx.Done():
				return
			case <-tick.C:
			}
		}
	}()
	defer func() { stop(); <-importerDone }()
	cleanup := time.NewTicker(time.Minute)
	for {
		select {
		case <-ctx.Done():
			shutdown, cancel := context.WithTimeout(context.Background(), 10*time.Second)
			defer cancel()
			if err := api.Shutdown(shutdown); err != nil {
				log.Print(err)
			}
			return
		case <-cleanup.C:
			s.expireTickets()
			if err := s.expireSessions(); err != nil {
				log.Print(err)
			}
		}
	}
}
