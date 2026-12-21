# Explicit browser fallback without recursive system dispatch.
dbus-user.talk org.sailfishos.browser.ui

# Car screen with Sailplay: replies and state of the SDK sessions are signals
# addressed to the car client that opened them (sailplay-sdk/README.md).
dbus-user.call org.sailplay.Client.*=org.sailplay.Session1.StateChanged@/org/sailplay/v1/*
dbus-user.call org.sailplay.Client.*=org.sailplay.Session1.RequestFinished@/org/sailplay/v1/*
dbus-user.call org.sailplay.Client.*=org.sailplay.Content1.ContentChanged@/org/sailplay/v1/*
dbus-user.call org.sailplay.Client.*=org.freedesktop.DBus.Properties.PropertiesChanged@/org/sailplay/v1/*
