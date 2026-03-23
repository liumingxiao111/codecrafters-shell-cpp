#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <map>
#include <set>
#include <readline/readline.h>
#include <readline/history.h>

int last_saved = 0;
bool eee=0;
void run_builtin(const std::vector<std::string>& res);
bool is_builtin(const std::string& cmd);

std::vector<std::string> tokenize(const std::string& str, const char& delimiters) {
	std::vector<std::string> res;
    std::string cur;

    enum State {
        NORMAL,
        SINGLE,
        DOUBLE
    };

    State state = NORMAL;

    for (size_t i = 0; i < str.size(); ++i) {
        int c = str[i];

        if (state == NORMAL) {
            if (c == delimiters) {
                if (!cur.empty()) {
                    res.push_back(cur);
                    cur.clear();
                }
            }
            else if (c == '\'') {
                state = SINGLE;
            }
            else if (c == '"') {
                state = DOUBLE;
            }
            else if (c == '\\') {
				i++;
                cur += str[i];
            }
            else {
                cur += c;
            }
        }
        else if (state == SINGLE) {
            if (c == '\'') {
                state = NORMAL;
            }
            else {
                cur += c;
            }
        }
        else if (state == DOUBLE) {
            if (c == '"') {
                state = NORMAL;
            }
            else if (c == '\\') {
				i++;
                cur += str[i];
            }
            else {
                cur += c;
            }
        }
    }

    if (!cur.empty()) {
        res.push_back(cur);
    }

	// std::cout<<res.size()<<std::endl;
	// for (int i = 0; i < res.size(); i++) {
	// 	std::cout << res[i] << '|';
	// 	std::cout<<std::endl;
	// }

	return res;
}

std::vector<std::string> commands;

std::vector<std::string> get_executables() {
    std::vector<std::string> result;
    const char* path_env = std::getenv("PATH");

    if (!path_env) return result;

    auto paths = tokenize(path_env, ':');

    std::set<std::string> unique;

    for (const auto& dir : paths) {
		if(!std::filesystem::exists(dir)){
			continue;
		}
        for (const auto& entry : std::filesystem::directory_iterator(dir)) {
            auto p = entry.path();

            if (!entry.is_directory()) {
                unique.insert(p.filename().string());
            }
        }
    }
	
    result.assign(unique.begin(), unique.end());
    return result;
}

char* file_generator(const char* text, int state) {
	static std::vector<std::string> files;
    static size_t index;
	static const char* need;
	static std::string ppp;
	
    if (state == 0) {
		int len=strlen(text);
		bool path=false;
		int pos=0,p=0;
		for(int i=0;i<len;i++){
			if(text[i]=='/'){
				path=true;
				pos=p;
			}
			p++;
		}

		files.clear();
		ppp.clear();
        index = 0;
        
		if(!path){
        	for (const auto& entry : std::filesystem::directory_iterator(".")) {
        	    files.push_back(entry.path().filename().string());
        	}
			need=text;
		}
		else{
			std::string tmp;

			for(int i=0;i<len;i++){
				if(i<=pos){
					ppp+=text[i];
				}
				else{
					tmp+=text[i];
				}
			}
			need=tmp.c_str();
        	for (const auto& entry : std::filesystem::directory_iterator(ppp)) {
        	    files.push_back(entry.path().filename().string());
        	}
		}
    }
    while (index < files.size()) {
        const std::string& f = files[index++];

		if (f.compare(0, strlen(need), need) == 0) {
		    std::filesystem::path display;
		
		    if (!ppp.empty()) {
		        display = std::filesystem::path(ppp) / f;
		    } else {
		        display = f;
		    }
		
		    if (std::filesystem::is_directory(display)) {
		        display += "/";
		        rl_completion_append_character = '\0';
		    } else {
		        rl_completion_append_character = ' ';
		    }
		
		    return strdup(display.string().c_str());
		}
    }

    return nullptr;
}

char* command_generator(const char* text, int state) {
    static size_t index;

    if (state == 0) {
        index = 0;
    }

    while (index < commands.size()) {
        const std::string& cmd = commands[index++];

        if (cmd.compare(0, strlen(text), text) == 0) {
            return strdup(cmd.c_str());
        }
    }

    return nullptr;
}

char** my_completion(const char* text, int start, int end) {
    rl_attempted_completion_over = 1;

    if (start == 0) {
        return rl_completion_matches(text, command_generator);
    } else {
        return rl_completion_matches(text, file_generator);
    }
}

std::vector<std::vector<std::string>> split_pipe(const std::vector<std::string>& tokens) {
    std::vector<std::vector<std::string>> cmds;
    std::vector<std::string> cur;

    for (auto& t : tokens) {
        if (t == "|") {
            if (!cur.empty()) {
                cmds.push_back(cur);
                cur.clear();
            }
        } else {
            cur.push_back(t);
        }
    }

    if (!cur.empty()) cmds.push_back(cur);

    return cmds;
}

std::vector<char*> build_argv(std::vector<std::string>& cmd) {
    std::vector<char*> argv;

    for (auto& s : cmd) {
        argv.push_back((char*)s.c_str());
    }

    argv.push_back(nullptr);
    return argv;
}

void run_pipeline(std::vector<std::vector<std::string>> cmds) {
    int n = cmds.size();

    int prev_fd = -1;

    std::vector<pid_t> children;

    for (int i = 0; i < n; i++) {
        int fd[2];

        if (i != n - 1) {
            pipe(fd);
        }

        pid_t pid = fork();

        if (pid == 0) {
            if (prev_fd != -1) {
                dup2(prev_fd, STDIN_FILENO);
                close(prev_fd);
            }

            if (i != n - 1) {
                dup2(fd[1], STDOUT_FILENO);
                close(fd[0]);
                close(fd[1]);
            }

			if (is_builtin(cmds[i][0])) {
			    run_builtin(cmds[i]);
			    exit(0);
			}

			auto argv = build_argv(cmds[i]);
			execvp(argv[0], argv.data());

			perror("execvp");
			exit(1);
        }

        children.push_back(pid);

        if (prev_fd != -1) {
            close(prev_fd);
        }

        if (i != n - 1) {
            close(fd[1]);
            prev_fd = fd[0];
        }
    }

    for (auto pid : children) {
        waitpid(pid, nullptr, 0);
    }
}

bool is_builtin(const std::string& cmd) {
    return cmd == "echo"
        || cmd == "type"
        || cmd == "pwd"
        || cmd == "exit"
        || cmd == "cd"
		|| cmd == "history";
}

void run_builtin(const std::vector<std::string>& res) {

	if (res[0] == "echo") {

			std::string outpath1,outpath2,outpath11,outpath22;
			bool redirect1 = false;
			bool redirect2 = false;
			bool redirect11 = false;
			bool redirect22 = false;
			int end=0;
			
			for (int i = 1; i < res.size(); i++) {
				if (res[i] == ">" || res[i] == "1>") {
					outpath1 = res[i + 1];
			        redirect1 = true;
			    }
			    if (res[i] == ">>" || res[i] == "1>>") {
					outpath11 = res[i + 1];
			        redirect11 = true;
			    }
			    if (res[i] == "2>") {
					outpath2 = res[i + 1];
			        redirect2 = true;
			    }
			    if (res[i] == "2>>") {
					outpath22 = res[i + 1];
			        redirect22 = true;
			    }
				if(!redirect1&&!redirect2&&!redirect11&&!redirect22){
					end=i;
				}
			}
			int saved = dup(STDOUT_FILENO);
			if(redirect1){
				int fd1 = open(outpath1.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
				dup2(fd1, STDOUT_FILENO);
				close(fd1);
			}
			if(redirect2){
				int fd2 = open(outpath2.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
				dup2(fd2, STDERR_FILENO);
				close(fd2);
			}
			if(redirect11){
				int fd11 = open(outpath11.c_str(), O_WRONLY | O_CREAT | O_APPEND , 0644);
				dup2(fd11, STDOUT_FILENO);
				close(fd11);
			}
			if(redirect22){
				int fd22 = open(outpath22.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0644);
				dup2(fd22, STDERR_FILENO);
				close(fd22);
			}
			for (int i = 1; i <= end; i++) {
				std::cout<<res[i]<<(i==end?'\n':' ');
			}
			if(redirect1){
				dup2(saved, STDOUT_FILENO);
				close(saved);
			}
			if(redirect2){
				dup2(saved, STDERR_FILENO);
				close(saved);
			}
			if(redirect11){
				dup2(saved, STDOUT_FILENO);
				close(saved);
			}
			if(redirect22){
				dup2(saved, STDERR_FILENO);
				close(saved);
			}
		
	}
	else if (res[0] == "exit") {
		eee=1;
	}
	else if (res[0] == "history") {
		if(res.size()==3){
			if(res[1]=="-r"){
				read_history(res[2].c_str());
				last_saved = history_length;
			}
			else if(res[1]=="-w"){
				write_history(res[2].c_str());
			}
			else if (res[1] == "-a") {
			    int new_count = history_length - last_saved;
			
			    if (new_count > 0) {
			        append_history(new_count, res[2].c_str());
			        last_saved = history_length;
			    }
			}
		}
		else if(res.size()==2){
			int begin = history_length;
			begin -= stoi(res[1]);
			for (int i = begin+1; i <= history_length; i++) {
    			HIST_ENTRY* e = history_get(i);
    			std::cout << i << " " << e->line << std::endl;
			}
		}
		else{
			for (int i = 1; i <= history_length; i++) {
    			HIST_ENTRY* e = history_get(i);
    			std::cout << i << " " << e->line << std::endl;
			}
		}
	}
	else if (res[0] == "pwd") {
		std::filesystem::path currentDir = std::filesystem::current_path();
		std::cout << currentDir.string() << std::endl;
	}
	else if (res[0] == "cd") {
		if(res[1] == "~") {
			const char* path = std::getenv("HOME");
			std::filesystem::current_path(path);
		}
		else if (std::filesystem::exists(res[1])) {
			std::filesystem::current_path(res[1]);
		}
		else {
			std::cout<<"cd: "<<res[1]<<": No such file or directory"<<std::endl;
		}
	}
	else if (res[0] == "type") {
		if (is_builtin(res[1])) {
			std::cout << res[1] << " is a shell builtin" << std::endl;
		}
		else {
			const char* path = std::getenv("PATH");
			auto paths = tokenize(path, ':');
			bool is_find = false;
			
			for (const auto& p : paths) {
				std::filesystem::path full = std::filesystem::path(p) / res[1];
				
				if (access(full.c_str(), X_OK) == 0) {
					is_find = true;
					std::cout << res[1] << " is " << full.string() << std::endl;
					break;
				}
			}
			if (!is_find) {
				std::cout << res[1] << ": not found" << std::endl;
			}
		}
	}
}

int main() {

	const char* histfile = std::getenv("HISTFILE");

    if (histfile) {
        read_history(histfile);
	    last_saved = history_length;
    }
	// Flush after every std::cout / std:cerr
	std::cout << std::unitbuf;
	std::cerr << std::unitbuf;

    commands = get_executables();

    commands.push_back("echo");
    commands.push_back("exit");
    commands.push_back("type");
    commands.push_back("pwd");

    rl_attempted_completion_function = my_completion;

	std::string input;

	while (1) {
        char* input = readline("$ ");

        if (!input) break;

        std::string line(input);

        if (!line.empty()) {
            add_history(input);
        }
		
		auto res = tokenize(input, ' ');

		auto cmds = split_pipe(res);

		if (cmds.size() > 1) {
    		run_pipeline(cmds);
		}
		else{
			
			if (is_builtin(cmds[0][0])) {
				run_builtin(cmds[0]);
				if(eee)
					break;
				continue;
			}
		
			const char* path = std::getenv("PATH");
			auto paths = tokenize(path, ':');
			
			bool is_find = false;
			
			for (const auto& p : paths) {
				std::filesystem::path full = std::filesystem::path(p) / res[0];

			    if (access(full.c_str(), X_OK) == 0) {
					is_find = true;
			        std::vector<char*> cargs;
			        std::string outpath1,outpath2,outpath11,outpath22;
			        bool redirect1 = false;
			        bool redirect2 = false;
			        bool redirect11 = false;
			        bool redirect22 = false;
			        for (int i = 0; i < res.size(); i++) {
						if (res[i] == ">" || res[i] == "1>") {
							outpath1 = res[i + 1];
			                redirect1 = true;
			            }
			            if (res[i] == "2>") {
							outpath2 = res[i + 1];
			                redirect2 = true;
			            }
						if (res[i] == ">>" || res[i] == "1>>") {
							outpath11 = res[i + 1];
			                redirect11 = true;
			            }
			            if (res[i] == "2>>") {
							outpath22 = res[i + 1];
			                redirect22 = true;
			            }
						if(!redirect1&&!redirect2&&!redirect11&&!redirect22){
							cargs.push_back((char*)res[i].c_str());
			    	    }
					}
			        cargs.push_back(nullptr);
			        pid_t pid = fork();
			        if (pid == 0) {
						if (redirect1) {
							int fd1 = open(outpath1.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
			                dup2(fd1, STDOUT_FILENO);
			                close(fd1);
			            }
			            if (redirect2) {
							int fd2 = open(outpath2.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
			                dup2(fd2, STDERR_FILENO);
			                close(fd2);
			            }
			            if (redirect11) {
							int fd11 = open(outpath11.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0644);
			                dup2(fd11, STDOUT_FILENO);
			                close(fd11);
			            }
			            if (redirect22) {
							int fd22 = open(outpath22.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0644);
			                dup2(fd22, STDERR_FILENO);
			                close(fd22);
			            }
			            execv(full.c_str(), cargs.data());
			            perror("execv failed");
			            exit(1);
			        }
			        else {
						waitpid(pid, nullptr, 0);
			        }
			        break;
			    }
			}
			if(!is_find){
				std::cout<<res[0]<<": command not found"<<std::endl;
			}
		}

		free(input);
	}
	
	if (histfile) {
		int new_count = history_length - last_saved;
			
		if (new_count > 0) {
			append_history(new_count, histfile);
	    }
	}

	return 0;
}
