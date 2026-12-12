import { mount } from "svelte";
import "./style.css";
import Cab from "./lib/components/ControllerPanel.svelte";
mount(Cab, { target: document.getElementById("app")! });
